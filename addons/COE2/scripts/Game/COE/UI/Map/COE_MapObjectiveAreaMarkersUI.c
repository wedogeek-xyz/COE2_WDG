//------------------------------------------------------------------------------
class COE_MapObjectiveAreaMarkersUI : SCR_MapUIBaseComponent
{
	[Attribute(defvalue: "0.5", uiwidget: UIWidgets.Slider, params: "0 1", desc: "Alpha value of the area marker color")]
	protected float m_fColorAlpha;
		
	[Attribute(defvalue: "32", params: "3 inf", desc: "Number of verices a circle should be approximated with")]
	protected int m_iCircleVertexCount;
	
	protected CanvasWidget m_wCanvas;
	protected COE_GameMode m_pGameMode;
	protected ref array<ref CanvasWidgetCommand> m_aDrawCommands = {};
	protected int m_iColor;

	// --- DRO Search Zones ---
	protected static const float DRO_FILL_ALPHA = 0.16;
	protected static const float DRO_HATCH_ALPHA = 0.28;
	protected static const float DRO_OUTLINE_ALPHA = 0.85;
	protected static const float DRO_HATCH_SPACING_PX = 14.0;
	protected static const float DRO_MIN_HATCH_RADIUS_PX = 20.0;

	protected int m_iDROFillColor;
	protected int m_iDROHatchColor;
	protected int m_iDROOutlineColor;
			
	//------------------------------------------------------------------------------------------------
	override void OnMapOpen(MapConfiguration config)
	{
		super.OnMapOpen(config);
		
		m_wCanvas = CanvasWidget.Cast(config.RootWidgetRef.FindAnyWidget("COE_Canvas"));
		m_pGameMode = COE_GameMode.GetInstance();
		
		COE_FactionManager factionManager = COE_FactionManager.Cast(GetGame().GetFactionManager());
		if (!factionManager || !factionManager.GetEnemyFaction())
			return;
		
		Color color = factionManager.GetEnemyFaction().GetFactionColor();
		color.SetA(m_fColorAlpha);
		m_iColor = color.PackToInt();

		Color baseColor = factionManager.GetEnemyFaction().GetFactionColor();
		Color fillColor = Color.FromInt(baseColor.PackToInt());
		fillColor.SetA(DRO_FILL_ALPHA);
		m_iDROFillColor = fillColor.PackToInt();

		Color hatchColor = Color.FromInt(baseColor.PackToInt());
		hatchColor.SetA(DRO_HATCH_ALPHA);
		m_iDROHatchColor = hatchColor.PackToInt();

		Color outlineColor = Color.FromInt(baseColor.PackToInt());
		outlineColor.SetA(DRO_OUTLINE_ALPHA);
		m_iDROOutlineColor = outlineColor.PackToInt();
	}			
	
	//------------------------------------------------------------------------------------------------
	override void Update(float timeSlice)
	{
		super.Update(timeSlice);
		
		if (!m_pGameMode || !m_wCanvas || !m_MapEntity)
			return;

		array<ref COE_AOParams> aoList = m_pGameMode.GetNextAOParams();
		if (!aoList)
			return;
		
		m_aDrawCommands.Clear();
		m_aDrawCommands.Reserve(aoList.Count());
		
		foreach (int i, COE_AOParams ao : aoList)
		{
			if (!ao)
				continue;
			
			KSC_Location location = ao.GetLocation();
			if (!location)
				continue;
			
			PolygonDrawCommand command = new PolygonDrawCommand();
			command.m_iColor = m_iColor;
			
			int x, y;
			m_MapEntity.WorldToScreen(location.m_vCenter[0], location.m_vCenter[2], x, y, true);
			float radius = m_pGameMode.GetAORadius() * m_MapEntity.GetCurrentZoom();
			command.m_Vertices = {};
			
			for (float angle = 0; angle < Math.PI2; angle += Math.PI2 / m_iCircleVertexCount)
			{
				command.m_Vertices.Insert(x + radius * Math.Cos(angle));
				command.m_Vertices.Insert(y + radius * Math.Sin(angle));
			}
			
			m_aDrawCommands.Insert(command);
		}
		
		// Pendant la phase EXECUTION, masque le grand cercle d'AO générique si configuré ainsi,
		// tout en le conservant lors de la sélection d'AO (INTERMISSION / BRIEFING).
		if (m_pGameMode && m_pGameMode.DRO_HideGlobalAOCircleDuringExecution() && m_pGameMode.COE_GetState() == COE_EGameModeState.EXECUTION)
			m_aDrawCommands.Clear();

		DRO_DrawTaskSearchZones();
		m_wCanvas.SetDrawCommands(m_aDrawCommands);
	}

	//------------------------------------------------------------------------------------------------
	protected void DRO_DrawTaskSearchZones()
	{
		if (!m_MapEntity)
			return;

		SCR_TaskSystem taskSystem = SCR_TaskSystem.GetInstance();
		if (!taskSystem)
			return;

		FactionKey factionKey = DRO_GetTargetFactionKey();
		array<SCR_Task> tasks = {};
		taskSystem.GetTasksByState(tasks, SCR_ETaskState.CREATED | SCR_ETaskState.ASSIGNED | SCR_ETaskState.PROGRESSED, factionKey);

		float zoom = m_MapEntity.GetCurrentZoom();
		if (zoom <= 0)
			return;

		foreach (SCR_Task task : tasks)
		{
			KSC_SubjectBaseTask subjectTask = KSC_SubjectBaseTask.Cast(task);
			if (!subjectTask || subjectTask.DRO_IsTargetConfirmed())
				continue;

			float worldRadius = subjectTask.DRO_GetSearchRadius();
			if (worldRadius <= 0)
				continue;

			vector pos = subjectTask.GetOrigin();
			int cx, cy;
			m_MapEntity.WorldToScreen(pos[0], pos[2], cx, cy, true);

			float screenRadius = worldRadius * zoom;
			if (screenRadius < 2.0)
				continue;

			DRO_AddSearchCircleCommands(cx, cy, screenRadius);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void DRO_AddSearchCircleCommands(int cx, int cy, float radius)
	{
		int segments = Math.Max(16, m_iCircleVertexCount);
		float stepAngle = Math.PI2 / segments;

		// 1. Disque semi-transparent
		PolygonDrawCommand fillCmd = new PolygonDrawCommand();
		fillCmd.m_iColor = m_iDROFillColor;
		fillCmd.m_Vertices = {};
		fillCmd.m_Vertices.Reserve(segments * 2);

		// 2. Contour net
		LineDrawCommand outlineCmd = new LineDrawCommand();
		outlineCmd.m_iColor = m_iDROOutlineColor;
		outlineCmd.m_fWidth = 2.0;
		outlineCmd.m_Vertices = {};
		outlineCmd.m_Vertices.Reserve((segments + 1) * 2);

		for (int i = 0; i < segments; i++)
		{
			float angle = i * stepAngle;
			float vx = cx + radius * Math.Cos(angle);
			float vy = cy + radius * Math.Sin(angle);

			fillCmd.m_Vertices.Insert(vx);
			fillCmd.m_Vertices.Insert(vy);

			outlineCmd.m_Vertices.Insert(vx);
			outlineCmd.m_Vertices.Insert(vy);
		}

		// Ferme le contour du cercle
		outlineCmd.m_Vertices.Insert(cx + radius);
		outlineCmd.m_Vertices.Insert(cy);

		m_aDrawCommands.Insert(fillCmd);

		// 3. Hachures diagonales à 45° à l'intérieur du cercle
		if (radius >= DRO_MIN_HATCH_RADIUS_PX)
			DRO_AddDiagonalHatchCommands(cx, cy, radius);

		m_aDrawCommands.Insert(outlineCmd);
	}

	//------------------------------------------------------------------------------------------------
	protected void DRO_AddDiagonalHatchCommands(int cx, int cy, float radius)
	{
		const float invSqrt2 = 0.70710678;
		float rSq = radius * radius;
		float spacing = DRO_HATCH_SPACING_PX;

		for (float offset = -radius + spacing * 0.5; offset < radius; offset += spacing)
		{
			float halfChordSq = rSq - offset * offset;
			if (halfChordSq <= 1.0)
				continue;

			float halfChord = Math.Sqrt(halfChordSq);

			// Coordonnées locales tournées à 45° autour de (cx, cy)
			float x1 = cx + (-halfChord - offset) * invSqrt2;
			float y1 = cy + (-halfChord + offset) * invSqrt2;
			float x2 = cx + (halfChord - offset) * invSqrt2;
			float y2 = cy + (halfChord + offset) * invSqrt2;

			LineDrawCommand hatchCmd = new LineDrawCommand();
			hatchCmd.m_iColor = m_iDROHatchColor;
			hatchCmd.m_fWidth = 1.0;
			hatchCmd.m_Vertices = {x1, y1, x2, y2};
			m_aDrawCommands.Insert(hatchCmd);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected FactionKey DRO_GetTargetFactionKey()
	{
		Faction localFaction = SCR_FactionManager.SGetLocalPlayerFaction();
		if (localFaction)
			return localFaction.GetFactionKey();

		COE_FactionManager factionManager = COE_FactionManager.Cast(GetGame().GetFactionManager());
		if (factionManager && factionManager.GetPlayerFaction())
			return factionManager.GetPlayerFaction().GetFactionKey();

		return string.Empty;
	}
}
