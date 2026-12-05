//------------------------------------------------------------------------------------------------
[SCR_BaseContainerLocalizedTitleField(propertyName: "m_sTaskName")]
class COE_FindIntelTaskBuilder : COE_BaseTaskBuilder
{
	[Attribute(defvalue: "{6BDCF13C3C65DC1F}Prefabs/Items/Misc/IntelligenceFolder_E_01/KSC_IntelligenceFolder_E_01.et", desc: "Prefab name of the intel object")]
	protected ResourceName m_sIntelPrefabName;
	
	//------------------------------------------------------------------------------------------------
	override KSC_BaseTask Build(COE_AO ao)
	{
		COE_GameMode gameMode = COE_GameMode.GetInstance();
		if (!gameMode)
			return null;
		
		COE_FactionManager factionManager = COE_FactionManager.Cast(GetGame().GetFactionManager());
		if (!factionManager)
			return null;
		
		IEntity structure; array<IEntity> tables = {};
		Tuple2<IEntity, array<ref PointInfo>> entry = ao.GetRandomBuildingWithSlots(EEditableEntityLabel.ROLE_SCOUT);
		if (entry)
		{
			structure = entry.param1;
			FindTables(structure, tables);
		}
		else
		{
			structure = ao.SpawnCampTentInFlatSlot();
			if (structure)
			{
				KSC_CompositionHelper.GetChildrenByXobSubstring(structure, "Table", tables);
				KSC_CompositionHelper.GetChildrenByXobSubstring(structure, "Desk", tables);
				ao.AddPositionToDefend(structure.GetOrigin());
			}
		}

		vector intelPos;
		bool useGroundFallback = tables.IsEmpty();

		if (!useGroundFallback)
		{
			IEntity table = tables.GetRandomElement();
			vector mins, maxs;
			table.GetWorldBounds(mins, maxs);
			intelPos = Vector((maxs[0] + mins[0]) * 0.5, maxs[1] + 0.08, (maxs[2] + mins[2]) * 0.5);
		}
		else
		{
			if (structure)
			{
				intelPos = structure.GetOrigin() + Vector(Math.RandomFloat(-1.5, 1.5), 0, Math.RandomFloat(-1.5, 1.5));
			}
			else
			{
				if (!ao.GetRandomCampFallbackPos(intelPos))
					return null;

				ao.AddPositionToDefend(intelPos);
			}
		}

		// Plaque le dossier sur la surface (table, plancher de tente ou terrain)
		TraceParam trace = new TraceParam();
		trace.Start = intelPos + Vector(0, 0.5, 0);
		trace.End = intelPos - Vector(0, 2.0, 0);
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		float hitFrac = GetGame().GetWorld().TraceMove(trace, null);
		if (hitFrac < 1.0)
			intelPos = trace.Start + (trace.End - trace.Start) * hitFrac + Vector(0, 0.005, 0);
		else
			intelPos[1] = SCR_TerrainHelper.GetTerrainY(intelPos) + 0.005;

		IEntity intel = KSC_GameTools.SpawnPrefab(m_sIntelPrefabName, intelPos, Math.RandomFloat(0, 360));
		if (!intel)
			return null;

		Physics phys = intel.GetPhysics();
		if (phys)
			phys.SetActive(ActiveState.INACTIVE);

		ao.AddEntity(intel);
		
		KSC_PickUpItemTask task = KSC_PickUpItemTask.Cast(SpawnTaskEntity(intel.GetOrigin()));
		if (!task)
			return null;
		
		task.SetParams(factionManager.GetPlayerFaction(), intel);
		return task;
	}
	
	protected ref array<IEntity> m_aTables;
	
	//------------------------------------------------------------------------------------------------
	protected void FindTables(IEntity structure, inout notnull array<IEntity> tables)
	{
		m_aTables = {};
		vector mins, maxs;
		structure.GetBounds(mins, maxs);
		vector transform[4];
		structure.GetWorldTransform(transform);
		GetGame().GetWorld().QueryEntitiesByOBB(mins, maxs, transform, QueryTablesCallback);
		tables.InsertAll(m_aTables);
	}
	
	//------------------------------------------------------------------------------------------------
	protected bool QueryTablesCallback(IEntity entity)
	{
		VObject vObject = entity.GetVObject();
		if (!vObject)
			return true;
		
		ResourceName xobName = vObject.GetResourceName();
		xobName.ToLower();
		if (xobName.IndexOf("table") >= 0 || xobName.IndexOf("desk") >= 0)
			m_aTables.Insert(entity);
		
		return true;
	}
}
