//------------------------------------------------------------------------------------------------
class COE_AOClass : KSC_AOClass
{
}

//------------------------------------------------------------------------------------------------
class COE_AO : KSC_AO
{
	protected ref array<IEntity> m_aEntities = {};
	protected ref array<KSC_BaseTask> m_aTasks = {};
	protected ref array<SCR_MapMarkerBase> m_aMarkers = {};
	protected COE_GameMode m_pGameMode;
	protected COE_FactionManager m_pFactionManager;
	protected COE_AOParams m_Params;
	protected ref KSC_AreaBase m_Area;
	
	protected int m_iAiCount = 0;
	protected int m_iMaxAICount;
	
	protected ref map<EEditableEntityLabel, ref array<vector>> m_mTerrainSlots = new map<EEditableEntityLabel, ref array<vector>>();
	protected ref map<EEditableEntityLabel, ref array<ref Tuple2<IEntity, array<ref PointInfo>>>> m_mBuildingSlots = new map<EEditableEntityLabel, ref array<ref Tuple2<IEntity, array<ref PointInfo>>>>();
	protected static ref map<EEditableEntityLabel, float> s_mSlotRadii;
	
	protected ref array<vector> m_aPositionsToDefend = {};
	protected ref array<vector> m_aEnemyPositionsToReveal = {};
	
	protected ref array<ref Tuple2<Turret, AIGroup>> m_aMortars = {};
	protected ref array<AIGroup> m_aAllGroups = {};
	protected ref array<AIGroup> m_aQRFGroups = {};
	protected ref ScriptInvoker<COE_AO> m_OnAllTasksFinished = new ScriptInvoker<COE_AO>();

	// --- DRO Search Zones ---
	protected ref array<KSC_SubjectBaseTask> m_aDROTasks = {};
	protected ref array<IEntity> m_aDRO_ScannedBuildings = {};
	protected ref array<IEntity> m_aDRO_ScannedTables = {};
	
	protected static const int TERRAIN_DATA_BUFFER_SIZE = 1000000;
			
	//------------------------------------------------------------------------------------------------
	void COE_AO(IEntitySource src, IEntity parent)
	{
		if (!Replication.IsServer())
			return;
		
		GetGame().GetCallqueue().CallLater(DelayedInit, 100);
	}
	
	//------------------------------------------------------------------------------------------------
	void SetParams(COE_AOParams params)
	{
		m_Params = params;
		m_Area = params.GetLocation().m_Area;
	}
	
	//------------------------------------------------------------------------------------------------
	void DelayedInit()
	{
		m_pGameMode = COE_GameMode.GetInstance();
		m_pFactionManager = COE_FactionManager.Cast(GetGame().GetFactionManager());
		m_iMaxAICount = m_pGameMode.GetTargetEnemyAICount();
		ScanTerrainSlots();
		ScanBuildingSlots();
		SetUpTasks();
		
		if (m_aTasks.IsEmpty())
		{
			SCR_EntityHelper.DeleteEntityAndChildren(this);
			return;
		}
		
		COE_EWDGWildernessStyle campStyle = COE_EWDGWildernessStyle.LIGHT_CAMP;
		bool isWilderness = (m_pGameMode && m_Params && m_pGameMode.IsWildernessLocation(m_Params.GetLocation(), campStyle));

		if (isWilderness)
			SetUpWildernessCamp(campStyle);
		else
			SetUpFortifications();

		SetUpRoadBlocks();
		SetUpSnipers();
		SetUpDefenders();
		SetUpPatrols();
		SetUpArmedVehicles(isWilderness, campStyle);
		SetUpMortars();
		
		if (!isWilderness)
		{
			SetUpCivlianVehicles();
			
			if (m_pGameMode.CiviliansEnabled())
				SetUpCivilians();
		}

		DRO_SpawnPhysicalIntel();
	}
	
	//------------------------------------------------------------------------------------------------
	protected void ScanTerrainSlots()
	{
		KSC_WorldSlotsConfig config = COE_GameMode.GetInstance().KSC_GetWorldSlotsConfig();
		vector mins, maxs;
		m_Area.GetBoundBox(mins, maxs);
		
		foreach (KSC_TerrainSlotConfig configEntry : config.m_mTerrainSlots)
		{
			array<vector> data = {};
			data.Reserve(TERRAIN_DATA_BUFFER_SIZE);
						
			for (int i = 0; i < configEntry.m_mMatrix.GetRowIcs().Count(); i++)
			{
				float x = configEntry.m_mMatrix.GetRowIcs()[i];
				if (x < mins[0] || x > maxs[0])
					continue;
				
				float z = configEntry.m_mMatrix.GetColIcs()[i];
				if (z < mins[2] || z > maxs[2])
					continue;
				
				vector v =  Vector(x, configEntry.m_mMatrix.GetData()[i], z);
				if (!m_Area.IsPointInArea(v))
					continue;
				
				data.Insert(v);
			}
			
			if (data.IsEmpty())
				continue;
			
			m_mTerrainSlots.Insert(configEntry.m_eLabel, data);
		}
		
		if (!s_mSlotRadii)
		{
			s_mSlotRadii =  new map<EEditableEntityLabel, float>();
			s_mSlotRadii[EEditableEntityLabel.SLOT_FLAT_SMALL] = 7;
			s_mSlotRadii[EEditableEntityLabel.SLOT_FLAT_MEDIUM] = 14;
			s_mSlotRadii[EEditableEntityLabel.SLOT_FLAT_LARGE] = 21;
			s_mSlotRadii[EEditableEntityLabel.SLOT_ROAD_SMALL] = 7;
			s_mSlotRadii[EEditableEntityLabel.SLOT_ROAD_MEDIUM] = 14;
			s_mSlotRadii[EEditableEntityLabel.SLOT_ROAD_LARGE] = 21;
		}
	}
	
	//------------------------------------------------------------------------------------------------
	protected void ScanBuildingSlots()
	{
		vector mins, maxs;
		m_Area.GetBoundBox(mins, maxs);
		GetGame().GetWorld().QueryEntitiesByAABB(mins, maxs, QueryBuildingCallback);
	}
	
	//------------------------------------------------------------------------------------------------
	protected bool QueryBuildingCallback(IEntity entity)
	{
		if (entity.GetParent())
			return true;
		
		VObject vObject = entity.GetVObject();
		if (!vObject)
			return true;
		
		ResourceName xobName = vObject.GetResourceName();
		
		foreach (KSC_BuildingSlotConfigEntry entry : m_pGameMode.KSC_GetWorldSlotsConfig().m_pBuildingSlotConfig.m_aBuildingSlots)
		{
			if (entry.m_sBuildingXobName != xobName)
				continue;
			
			array<ref Tuple2<IEntity, array<ref PointInfo>>> slots;
			if (m_mBuildingSlots.Contains(entry.m_eLabel))
			{
				slots = m_mBuildingSlots[entry.m_eLabel];
			}
			else
			{
				slots = {};
				m_mBuildingSlots[entry.m_eLabel] = slots;
			}
			
			slots.Insert(new Tuple2<IEntity, array<ref PointInfo>>(entity, entry.m_aUnitPositions));
		}
		
		return true;
	}
	
	//------------------------------------------------------------------------------------------------
	Tuple2<IEntity, array<ref PointInfo>> GetRandomBuildingWithSlots(EEditableEntityLabel label, bool addGarrison = true, bool blockSlot = false)
	{
		array<ref Tuple2<IEntity, array<ref PointInfo>>> buildingEntries;
		if (!m_mBuildingSlots.Find(label, buildingEntries))
			return null;
		
		if (buildingEntries.IsEmpty())
			return null;
		
		Tuple2<IEntity, array<ref PointInfo>> entry = buildingEntries.GetRandomElement();
		
		if (blockSlot)
			buildingEntries.RemoveItem(entry);
		
		if (addGarrison)
		{			
			array<ResourceName> entries = {};
			m_pFactionManager.GetFactionEntityListWithLabel(m_pFactionManager.GetEnemyFaction(), EEntityCatalogType.GROUP, EEditableEntityLabel.GROUPSIZE_SMALL, entries);
			if (entries.IsEmpty())
				return entry;
			
			foreach (PointInfo point : entry.param2)
			{
				point.Init(entry.param1);
				vector transform[4];
				point.GetWorldTransform(transform);
				
				SCR_AIGroup group = SpawnGroupPrefab(entries.GetRandomElement(), transform[3]);
				if (!group)
					return entry;
				
				KSC_AITasks.Defend(group, transform[3], 10);
				AddGroup(group);
			}
		}
		
		return entry;
	}
	
	protected ref array<ref Tuple2<vector, float>> m_aSniperPoints;
	protected ref set<IEntity> m_aSniperStructures;
	
	//------------------------------------------------------------------------------------------------
	void SetUpSnipers()
	{
		m_aSniperPoints = {};
		m_aSniperStructures = new set<IEntity>();
		vector mins, maxs;
		m_Area.GetBoundBox(mins, maxs);
		GetGame().GetWorld().QueryEntitiesByAABB(mins, maxs, SpawnSnipersOnBuildingsCallback);
		if (m_aSniperPoints.IsEmpty())
			return;
		
		array<ResourceName> entries = {};
		m_pFactionManager.GetFactionEntityListWithLabel(m_pFactionManager.GetEnemyFaction(), EEntityCatalogType.CHARACTER, EEditableEntityLabel.ROLE_SHARPSHOOTER, entries);
		if (entries.IsEmpty())
			return;
		
		int minCount = m_iMaxAICount / 10;
		int count = Math.RandomIntInclusive(minCount, minCount+1);
		for (int i = 0; i < count; i++)
		{
			int idx = m_aSniperPoints.GetRandomIndex();
			Tuple2<vector, float> point = m_aSniperPoints[idx];
			SCR_ChimeraCharacter char = KSC_GameTools.SpawnCharacterPrefab(entries.GetRandomElement(), point.param1, point.param2);
			AddEntity(char);
			AIWaypoint wp = KSC_GameTools.SpawnWaypointPrefab("{84FB298EA1F2C7CE}Prefabs/AI/Waypoints/KSC_AIWaypoint_Defend_0m.et", point.param1);
			KSC_AIHelper.GetGroup(char).AddWaypoint(wp);
			AddEntity(wp);
			m_aSniperPoints.Remove(idx);
			
			if (m_aSniperPoints.IsEmpty())
				return;
		}
	}
	
	//------------------------------------------------------------------------------------------------
	protected bool SpawnSnipersOnBuildingsCallback(IEntity entity)
	{
		if (entity.GetParent())
			return true;
		
		VObject vObject = entity.GetVObject();
		if (!vObject)
			return true;
		
		// Workaround: Same structure can be queried multiple times
		if (m_aSniperStructures.Contains(entity))
			return true;
		
		ResourceName xobName = vObject.GetResourceName();
		
		foreach (KSC_BuildingSlotConfigEntry entry : m_pGameMode.KSC_GetWorldSlotsConfig().m_pBuildingSlotConfig.m_aBuildingSlots)
		{
			if (entry.m_eLabel != EEditableEntityLabel.ROLE_SHARPSHOOTER)
				continue;
			
			if (entry.m_sBuildingXobName != xobName)
				continue;
			
			PointInfo point = entry.m_aUnitPositions.GetRandomElement();
			point.Init(entity);
			vector transform[4];
			point.GetWorldTransform(transform);
			m_aSniperPoints.Insert(new Tuple2<vector, float>(transform[3], transform[2].ToYaw()));
			m_aSniperStructures.Insert(entity);
		}
		
		return true;
	}
	
	//------------------------------------------------------------------------------------------------
	void SetUpTasks()
	{
		foreach (COE_BaseTaskBuilder taskBuilder : m_Params.GetTaskBuilders())
		{
			KSC_BaseTask task = taskBuilder.Build(this);
			if (!task)
				continue;
			
			m_aTasks.Insert(task);
		}
		
		SCR_Task.GetOnTaskStateChanged().Insert(OnTaskStateChanged);

		if (m_aTasks.IsEmpty())
			return;

		float initialRadius = 300.0;
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (cfg && cfg.m_fDRO_InitialSearchRadius > 0)
		{
			initialRadius = cfg.m_fDRO_InitialSearchRadius;
		}
		else
		{
			COE_GameMode gameMode = COE_GameMode.GetInstance();
			if (gameMode)
				initialRadius = gameMode.DRO_GetEffectiveInitialSearchRadius();
		}

		if (initialRadius <= 0)
			return;

		foreach (KSC_BaseTask task : m_aTasks)
		{
			if (!task)
				continue;

			// Exclure la tâche de nettoyage de zone globale
			if (KSC_ClearAreaTask.Cast(task))
				continue;

			KSC_SubjectBaseTask subjectTask = KSC_SubjectBaseTask.Cast(task);
			if (!subjectTask)
				continue;

			subjectTask.DRO_InitSearchZone(initialRadius);
			m_aDROTasks.Insert(subjectTask);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	//! Construit un avant-poste fortifié (FOB) ou un camp léger/bivouac sur une zone hors villes.
	void SetUpWildernessCamp(COE_EWDGWildernessStyle style)
	{
		int tentCount = Math.RandomIntInclusive(1, 2);
		int fortCount = Math.RandomIntInclusive(1, 2);
		array<EEditableEntityLabel> fortLabels = {
			EEditableEntityLabel.SLOT_FLAT_SMALL,
			EEditableEntityLabel.SLOT_FLAT_MEDIUM
		};

		if (style == COE_EWDGWildernessStyle.FOB_FORTIFIED)
		{
			tentCount = Math.RandomIntInclusive(2, 3);
			fortCount = Math.RandomIntInclusive(4, 6);
			fortLabels = {
				EEditableEntityLabel.SLOT_FLAT_LARGE,
				EEditableEntityLabel.SLOT_FLAT_MEDIUM,
				EEditableEntityLabel.SLOT_FLAT_SMALL
			};
		}

		int tentsSpawned = 0;
		for (int i = 0; i < tentCount; i++)
		{
			IEntity tent = SpawnCampTentInFlatSlot();
			if (!tent)
				break;

			vector tentPos = tent.GetOrigin();
			AddPositionToDefend(tentPos);
			AddEnemyPositionToReveal(tentPos);
			tentsSpawned++;
		}

		int fortsSpawned = 0;
		while (fortsSpawned < fortCount && !fortLabels.IsEmpty())
		{
			EEditableEntityLabel label = fortLabels.GetRandomElement();
			array<ResourceName> entries = {};
			m_pFactionManager.GetFactionEntityListWithLabels(m_pFactionManager.GetEnemyFaction(), EEntityCatalogType.COMPOSITION,
				includedLabels: {label, EEditableEntityLabel.TRAIT_FORTIFICATION},
				excludedLabels: {EEditableEntityLabel.TRAIT_MORTAR},
			entries);

			if (entries.IsEmpty())
			{
				fortLabels.RemoveItem(label);
				continue;
			}

			IEntity structure = SpawnInRandomFlatSlot(entries.GetRandomElement(), label);
			if (!structure)
			{
				fortLabels.RemoveItem(label);
				continue;
			}

			m_aEnemyPositionsToReveal.Insert(structure.GetOrigin());
			SpawnTurretOccupants(structure);
			SpawnSmartInteractionOccupants(structure);
			fortsSpawned++;
		}

		string styleLabel = "Camp leger";
		if (style == COE_EWDGWildernessStyle.FOB_FORTIFIED)
			styleLabel = "FOB fortifie";

		Print(string.Format("[COE_WDG] Camp hors ville construit (%1) : %2 tente(s), %3 fortification(s).", styleLabel, tentsSpawned, fortsSpawned), LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	//! Fait apparaître une tente ennemie (ou FIA en repli) sur un slot plat disponible.
	IEntity SpawnCampTentInFlatSlot()
	{
		if (!m_pFactionManager)
			return null;

		array<ResourceName> entries = {};
		array<Faction> factionsToConsider = {m_pFactionManager.GetEnemyFaction(), m_pFactionManager.GetFactionByKey("FIA")};
		foreach (Faction faction : factionsToConsider)
		{
			if (!faction)
				continue;

			m_pFactionManager.GetFactionEntityListWithLabel(faction, EEntityCatalogType.COMPOSITION, EEditableEntityLabel.KSC_TRAIT_TENT, entries);
			if (!entries.IsEmpty())
				break;
		}

		if (entries.IsEmpty())
			return null;

		array<EEditableEntityLabel> slotLabels = {
			EEditableEntityLabel.SLOT_FLAT_SMALL,
			EEditableEntityLabel.SLOT_FLAT_MEDIUM,
			EEditableEntityLabel.SLOT_FLAT_LARGE
		};

		foreach (EEditableEntityLabel label : slotLabels)
		{
			IEntity structure = SpawnInRandomFlatSlot(entries.GetRandomElement(), label, false);
			if (structure)
				return structure;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Retourne une position de repli dégagée sur terrain plat pour les tâches sans bâtiment ni tente.
	bool GetRandomCampFallbackPos(out vector pos)
	{
		array<EEditableEntityLabel> slotLabels = {
			EEditableEntityLabel.SLOT_FLAT_SMALL,
			EEditableEntityLabel.SLOT_FLAT_MEDIUM,
			EEditableEntityLabel.SLOT_FLAT_LARGE
		};

		foreach (EEditableEntityLabel label : slotLabels)
		{
			if (GetRandomTerrainSlot(pos, label, true))
			{
				pos[1] = SCR_TerrainHelper.GetTerrainY(pos);
				return true;
			}
		}

		pos = GetOrigin();
		pos[1] = SCR_TerrainHelper.GetTerrainY(pos);
		SCR_WorldTools.FindEmptyTerrainPosition(pos, pos, 25);
		pos[1] = SCR_TerrainHelper.GetTerrainY(pos);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! --- To Do: Refactor duplicate code from SetUpRoadBlocks
	void SetUpFortifications()
	{
		array<EEditableEntityLabel> labels = {EEditableEntityLabel.SLOT_FLAT_SMALL, EEditableEntityLabel.SLOT_FLAT_MEDIUM, EEditableEntityLabel.SLOT_FLAT_LARGE};
		
		int count = Math.RandomIntInclusive(4, 6);
		int counter = 0;
		while (counter < count)
		{
			if (labels.IsEmpty())
				break;
			
			EEditableEntityLabel label = labels.GetRandomElement();
			array<ResourceName> entries = {};
			m_pFactionManager.GetFactionEntityListWithLabels(m_pFactionManager.GetEnemyFaction(), EEntityCatalogType.COMPOSITION,
				includedLabels: {label, EEditableEntityLabel.TRAIT_FORTIFICATION},
				excludedLabels: {EEditableEntityLabel.TRAIT_MORTAR},
			entries);
			
			if (entries.IsEmpty())
			{
				labels.RemoveItem(label);
				continue;
			}
			
			IEntity structure = SpawnInRandomFlatSlot(entries.GetRandomElement(), label);
			if (!structure)
			{
				labels.RemoveItem(label);
				continue;
			}
			
			m_aEnemyPositionsToReveal.Insert(structure.GetOrigin());
			AddEntity(structure);
						
			SpawnTurretOccupants(structure);
			SpawnSmartInteractionOccupants(structure);
			
			counter++;
		}
	}
	
	//------------------------------------------------------------------------------------------------
	void SetUpRoadBlocks()
	{
		array<EEditableEntityLabel> labels = {EEditableEntityLabel.SLOT_ROAD_SMALL, EEditableEntityLabel.SLOT_ROAD_MEDIUM, EEditableEntityLabel.SLOT_ROAD_LARGE};
		
		int count = Math.RandomIntInclusive(3, 5);
		int counter = 0;
		while (counter < count)
		{
			if (labels.IsEmpty())
				break;
			
			EEditableEntityLabel label = labels.GetRandomElement();
			array<ResourceName> entries = {};
			m_pFactionManager.GetFactionEntityListWithLabel(m_pFactionManager.GetEnemyFaction(), EEntityCatalogType.COMPOSITION, label, entries);
			
			if (entries.IsEmpty())
			{
				labels.RemoveItem(label);
				continue;
			}
			
			IEntity structure = SpawnInRandomRoadSlot(entries.GetRandomElement(), label);
			if (!structure)
			{
				labels.RemoveItem(label);
				continue;
			}
			
			m_aEnemyPositionsToReveal.Insert(structure.GetOrigin());
			AddEntity(structure);
			SpawnTurretOccupants(structure);
			SpawnSmartInteractionOccupants(structure);
			counter++;
		}
	}
	
	/*
	//------------------------------------------------------------------------------------------------
	bool SpawnDriver(IEntity entity)
	{
		SCR_ChimeraCharacter char = KSC_GameTools.SpawnCharacterPrefab(entries.GetRandomElement(), turret.GetOrigin());
		
		AIAgent agent = char.GetAIControlComponent().GetAIAgent();
		if (agent)
		{
			SCR_AIConfigComponent aiConfig = SCR_AIConfigComponent.Cast(agent.FindComponent(SCR_AIConfigComponent));
			if (aiConfig)
				aiConfig.m_bKSC_EnableGetOutVehicle = false;
		}

		AddEntity(char);
		CompartmentAccessComponent compartmentAccess = char.GetCompartmentAccessComponent();
		GetGame().GetCallqueue().CallLater(compartmentAccess.GetInVehicle, 1000, false, turret, slot, true, -1, ECloseDoorAfterActions.CLOSE_DOOR, true);
	}
	*/
	
	//------------------------------------------------------------------------------------------------
	bool SpawnTurretOccupants(IEntity entity)
	{
		array<Turret> turrets = {};
		KSC_CompositionHelperT<Turret>.GetChildrenByType(entity, turrets);
		if (turrets.IsEmpty())
			return false;
		
		foreach (Turret turret : turrets)
		{
			SCR_BaseCompartmentManagerComponent compartmentManager = SCR_BaseCompartmentManagerComponent.Cast(turret.FindComponent(SCR_BaseCompartmentManagerComponent));
			if (!compartmentManager)
				continue;
			
			array<BaseCompartmentSlot> slots = {};
			compartmentManager.GetCompartmentsOfType(slots, ECompartmentType.TURRET);
			if (slots.IsEmpty())
				continue;
			
			BaseWeaponManagerComponent weaponManager = BaseWeaponManagerComponent.Cast(turret.FindComponent(BaseWeaponManagerComponent));
			if (!weaponManager)
				continue;
			
			// Exclude commander turrets that have only dummy weapons
			BaseWeaponComponent weapon = weaponManager.GetCurrent();
			if (!weapon || weapon.GetWeaponType() == EWeaponType.WT_NONE)
				continue;
			
			EEditableEntityLabel roleLabel = EEditableEntityLabel.ROLE_RIFLEMAN;
			if (Vehicle.Cast(entity))
				roleLabel = EEditableEntityLabel.TRAIT_VEHICLE_CREW;
			
			array<ResourceName> entries = {};
			m_pFactionManager.GetFactionEntityListWithLabel(m_pFactionManager.GetEnemyFaction(), EEntityCatalogType.CHARACTER, roleLabel, entries);
			if (entries.IsEmpty())
				m_pFactionManager.GetFactionEntityListWithLabel(m_pFactionManager.GetEnemyFaction(), EEntityCatalogType.CHARACTER, EEditableEntityLabel.ROLE_RIFLEMAN, entries);
			
			if (entries.IsEmpty())
				continue;
			
			foreach (BaseCompartmentSlot slot : slots)
			{
				SCR_ChimeraCharacter char = KSC_GameTools.SpawnCharacterPrefab(entries.GetRandomElement(), turret.GetOrigin());
				
				AIAgent agent = char.GetAIControlComponent().GetAIAgent();
				if (agent)
				{
					SCR_AIConfigComponent aiConfig = SCR_AIConfigComponent.Cast(agent.FindComponent(SCR_AIConfigComponent));
					if (aiConfig)
						aiConfig.m_bKSC_EnableGetOutVehicle = false;
				}

				AddEntity(char);
				CompartmentAccessComponent compartmentAccess = char.GetCompartmentAccessComponent();
				GetGame().GetCallqueue().CallLater(compartmentAccess.GetInVehicle, 1000, false, turret, slot, true, -1, ECloseDoorAfterActions.CLOSE_DOOR, true);
			}
		}
		
		return true;
	}
	
	//------------------------------------------------------------------------------------------------
	protected bool SpawnSmartInteractionOccupants(IEntity entity)
	{
		array<Managed> sentinels = {};
		KSC_CompositionHelper.GetChildComponentsByType(entity, SCR_AISmartActionSentinelComponent, sentinels);
		// Exclude interaction points on barricades
		if (sentinels.IsEmpty() || entity.GetPrefabData().GetPrefabName().IndexOf("Barricade") >= 0)
			return false;

		array<ResourceName> entries = {};
		m_pFactionManager.GetFactionEntityListWithLabel(m_pFactionManager.GetEnemyFaction(), EEntityCatalogType.GROUP, EEditableEntityLabel.GROUPSIZE_SMALL, entries);
		if (entries.IsEmpty())
			return false;
		
		SCR_AIGroup group = SpawnGroupPrefab(entries.GetRandomElement(), entity.GetOrigin());
		if (!group)
			return false;
		
		KSC_AITasks.Defend(group, entity.GetOrigin(), 5);
		AddGroup(group);
		return true;	
	}
	
	//------------------------------------------------------------------------------------------------
	void SetUpDefenders()
	{
		array<ResourceName> entries = {};
		m_pFactionManager.GetFactionEntityListWithLabel(m_pFactionManager.GetEnemyFaction(), EEntityCatalogType.GROUP, EEditableEntityLabel.GROUPSIZE_MEDIUM, entries);
		m_pFactionManager.GetFactionEntityListWithLabel(m_pFactionManager.GetEnemyFaction(), EEntityCatalogType.GROUP, EEditableEntityLabel.GROUPSIZE_LARGE, entries);
		
		foreach (vector posToDefend : m_aPositionsToDefend)
		{
			vector pos = posToDefend;
			SCR_WorldTools.FindEmptyTerrainPosition(pos, posToDefend, 10);
			SCR_AIGroup group = SpawnGroupPrefab(entries.GetRandomElement(), pos);
			if (!group)
				break;
			
			KSC_AITasks.Defend(group, posToDefend, 15); 
			AddGroup(group);
			m_aEnemyPositionsToReveal.Insert(posToDefend);
		}
		
		entries.Clear();
		m_pFactionManager.GetFactionEntityListWithLabel(m_pFactionManager.GetEnemyFaction(), EEntityCatalogType.GROUP, EEditableEntityLabel.ENTITYTYPE_GROUP, entries);
		
		// Put half of AI inside inner area
		while (m_iAiCount < m_iMaxAICount / 2)
		{
			SCR_AIGroup group = SpawnGroupPrefab(entries.GetRandomElement(), GetOrigin());
			if (!group)
				break;
			
			vector pos = KSC_AITasks.Defend(group, m_Area);
			AddGroup(group);
			m_aEnemyPositionsToReveal.Insert(pos);
			
			array<AIWaypoint> waypoints = {};
			group.GetWaypoints(waypoints);
			
			if (!waypoints.IsEmpty())
			{
				KSC_SpawnGroupHelperComponent spawnGroupHelper = KSC_SpawnGroupHelperComponent.Cast(group.FindComponent(KSC_SpawnGroupHelperComponent));
				spawnGroupHelper.SetCenter(waypoints[0].GetOrigin());
			}
		}
	}
	
	//------------------------------------------------------------------------------------------------
	void SetUpPatrols()
	{
		array<ResourceName> entries = {};
		m_pFactionManager.GetFactionEntityListWithLabel(m_pFactionManager.GetEnemyFaction(), EEntityCatalogType.GROUP, EEditableEntityLabel.ENTITYTYPE_GROUP, entries);
		
		KSC_CircleArea patrolArea = KSC_CircleArea(GetOrigin(), m_pGameMode.GetAORadius());
		
		while (m_iAiCount < m_iMaxAICount)
		{
			SCR_AIGroup group = SpawnGroupPrefab(entries.GetRandomElement(), GetOrigin());
			if (!group)
				break;
			
			KSC_AITasks.Patrol(group, patrolArea);
			AddGroup(group);
			
			array<AIWaypoint> waypoints = {};
			group.GetWaypoints(waypoints);
			
			// Move group to position of last waypoint
			if (!waypoints.IsEmpty())
			{
				AIWaypointCycle wpCycle = AIWaypointCycle.Cast(waypoints[0]);
				if (wpCycle)
					wpCycle.GetWaypoints(waypoints);
				
				KSC_SpawnGroupHelperComponent spawnGroupHelper = KSC_SpawnGroupHelperComponent.Cast(group.FindComponent(KSC_SpawnGroupHelperComponent));
				spawnGroupHelper.SetCenter(waypoints[waypoints.Count() - 1].GetOrigin());
			}
		}
	}
	
	//------------------------------------------------------------------------------------------------
	void SetUpArmedVehicles(bool isWilderness = false, COE_EWDGWildernessStyle campStyle = COE_EWDGWildernessStyle.LIGHT_CAMP)
	{
		// Only include cars if no tanks or APCs are available
		array<ResourceName> entries = {};
		m_pFactionManager.GetFactionEntityListWithLabels(m_pFactionManager.GetEnemyFaction(), EEntityCatalogType.VEHICLE,
			includedLabels: {EEditableEntityLabel.TRAIT_ARMED},
			excludedLabels: {EEditableEntityLabel.VEHICLE_HELICOPTER, EEditableEntityLabel.VEHICLE_CAR},
		entries);
		
		if (entries.IsEmpty())
		{
			m_pFactionManager.GetFactionEntityListWithLabels(m_pFactionManager.GetEnemyFaction(), EEntityCatalogType.VEHICLE,
				includedLabels: {EEditableEntityLabel.TRAIT_ARMED},
				excludedLabels: {EEditableEntityLabel.VEHICLE_HELICOPTER},
			entries);
		}
		
		if (entries.IsEmpty())
			return;
		
		int targetCount = m_pGameMode.GetEnemyArmedVehicleCount();
		if (isWilderness && campStyle == COE_EWDGWildernessStyle.LIGHT_CAMP)
			targetCount = Math.Min(1, targetCount);

		for (int i = 0; i < targetCount; i++)
		{
			vector pos;
			float rotation;
			if (!GetRandomVehicleSpawnPos(pos, rotation))
				return;
			
			IEntity vehicle = KSC_GameTools.SpawnVehiclePrefab(entries.GetRandomElement(), pos, rotation);
			if (!vehicle)
				return;
			
			AddEntity(vehicle);
			SpawnTurretOccupants(vehicle);
			m_aEnemyPositionsToReveal.Insert(pos);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	void SetUpMortars()
	{
		array<ResourceName> mortarEntries = {};
		m_pFactionManager.GetFactionEntityListWithLabel(m_pFactionManager.GetEnemyFaction(), EEntityCatalogType.COMPOSITION, EEditableEntityLabel.TRAIT_MORTAR, mortarEntries);
		if (!mortarEntries)
			return;
		
		array<ResourceName> gunnerEntries = {};
		m_pFactionManager.GetFactionEntityListWithLabel(m_pFactionManager.GetEnemyFaction(), EEntityCatalogType.CHARACTER, EEditableEntityLabel.ROLE_RIFLEMAN, gunnerEntries);
		if (!gunnerEntries)
			return;
		
		for (int i = 0; i < m_pGameMode.GetEnemyMortarCount(); ++i)
		{
			IEntity structure = SpawnInRandomFlatSlot(mortarEntries.GetRandomElement(), EEditableEntityLabel.SLOT_FLAT_SMALL);
			if (!structure)
				return;
			
			AddEntity(structure);
			
			array<Turret> turrets = {};
			KSC_CompositionHelperT<Turret>.GetChildrenByType(structure, turrets);
			if (turrets.IsEmpty())
				return;
			
			Turret mortar = turrets.GetRandomElement();
			SCR_ChimeraCharacter char = KSC_GameTools.SpawnCharacterPrefab(gunnerEntries.GetRandomElement(), mortar.GetOrigin());
			AddEntity(char);
			
			AIGroup group = KSC_AIHelper.GetGroup(char);
			KSC_AITasks.Defend(group, mortar.GetOrigin(), 5);
			m_aMortars.Insert(new Tuple2<Turret, AIGroup>(mortar, group));
		}
	}
	
	//------------------------------------------------------------------------------------------------
	void SetUpCivilians()
	{
		array<ResourceName> entries = {};
		m_pFactionManager.GetFactionEntityListWithLabel(m_pFactionManager.GetCivilianFaction(), EEntityCatalogType.CHARACTER, EEditableEntityLabel.ENTITYTYPE_CHARACTER, entries);
		int count = Math.RandomIntInclusive(8, 12);
		int counter = 0;
		
		while (counter < count)
		{
			SCR_ChimeraCharacter char = KSC_GameTools.SpawnCharacterPrefab(entries.GetRandomElement(), GetOrigin());
			if (!char)
				break;
			
			AIGroup group = KSC_AIHelper.GetGroup(char);
			if (!group)
				break;
			
			KSC_AITasks.Patrol(group, m_Area);
			AddGroup(group);
			
			array<AIWaypoint> waypoints = {};
			group.GetWaypoints(waypoints);
			
			// Move character to position of last waypoint
			if (!waypoints.IsEmpty())
			{
				AIWaypointCycle wpCycle = AIWaypointCycle.Cast(waypoints[0]);
				if (wpCycle)
					wpCycle.GetWaypoints(waypoints);
				
				char.SetOrigin(waypoints[waypoints.Count() - 1].GetOrigin());
			}
			
			counter++;
		}
	}
	
	//------------------------------------------------------------------------------------------------
	void SetUpCivlianVehicles()
	{
		array<ResourceName> entries = {};
		m_pFactionManager.GetFactionEntityListWithLabels(m_pFactionManager.GetCivilianFaction(), EEntityCatalogType.VEHICLE,
			includedLabels: {EEditableEntityLabel.ENTITYTYPE_VEHICLE},
			excludedLabels: {EEditableEntityLabel.VEHICLE_HELICOPTER, EEditableEntityLabel.TRAIT_ARMED},
		entries);
		
		if (entries.IsEmpty())
			return;
		
		int count = Math.RandomIntInclusive(3, 5);
		
		for (int i = 0; i < count; i++)
		{
			vector pos;
			float rotation;
			if (!GetRandomParkingSlot(pos, rotation))
				return;
			
			IEntity vehicle = KSC_GameTools.SpawnVehiclePrefab(entries.GetRandomElement(), pos, rotation);
			if (!vehicle)
				return;
			
			AddEntity(vehicle);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	bool GetRandomParkingSlot(out vector pos, out float rotation, bool blockSlots = true)
	{
		array<EEditableEntityLabel> labels = {EEditableEntityLabel.SLOT_ROAD_SMALL, EEditableEntityLabel.SLOT_ROAD_MEDIUM, EEditableEntityLabel.SLOT_ROAD_LARGE};
		
		while (!labels.IsEmpty())
		{
			EEditableEntityLabel label = labels.GetRandomElement();
			if (!GetRandomTerrainSlot(pos, label, blockSlots))
			{
				labels.RemoveItem(label);
				continue;
			}
			
			rotation = pos[1] + 180 * Math.RandomIntInclusive(0, 1);
			pos[1] = SCR_TerrainHelper.GetTerrainY(pos);
			
			float radius = 1.5;
			
			if (label == EEditableEntityLabel.SLOT_ROAD_LARGE)
			{
				radius = 3.5;
			}
			else if (label == EEditableEntityLabel.SLOT_ROAD_MEDIUM)
			{
				radius = 2.5;
			}
			
			pos += radius * Vector(Math.Cos(Math.DEG2RAD * rotation), 0, -Math.Sin(Math.DEG2RAD * rotation));
			return true;
		}
		
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Recherche une place de stationnement routière, avec repli sur un slot plat (champs / FOB).
	bool GetRandomVehicleSpawnPos(out vector pos, out float rotation, bool blockSlots = true)
	{
		if (GetRandomParkingSlot(pos, rotation, blockSlots))
			return true;

		array<EEditableEntityLabel> flatLabels = {
			EEditableEntityLabel.SLOT_FLAT_MEDIUM,
			EEditableEntityLabel.SLOT_FLAT_LARGE,
			EEditableEntityLabel.SLOT_FLAT_SMALL
		};

		foreach (EEditableEntityLabel label : flatLabels)
		{
			if (!GetRandomTerrainSlot(pos, label, blockSlots))
				continue;

			rotation = pos[1] + 90 * Math.RandomInt(0, 4);
			pos[1] = SCR_TerrainHelper.GetTerrainY(pos);
			SCR_WorldTools.FindEmptyTerrainPosition(pos, pos, 6);
			pos[1] = SCR_TerrainHelper.GetTerrainY(pos);

			array<IEntity> trees = {};
			KSC_WorldTools.GetEntitiesByType(trees, Tree, KSC_CircleArea(pos, 6));
			if (!trees.IsEmpty())
			{
				array<EntityID> treeIDs = {};
				treeIDs.Reserve(trees.Count());
				foreach (IEntity tree : trees)
				{
					treeIDs.Insert(tree.GetID());
				}

				ACE_LoadtimeEntityManager entityManager = ACE_LoadtimeEntityManager.GetInstance();
				if (entityManager)
					entityManager.DeleteEntitiesByIdGlobal(treeIDs);
			}

			return true;
		}

		return false;
	}
	
	//------------------------------------------------------------------------------------------------
	SCR_AIGroup SpawnGroupPrefab(ResourceName prefabName, vector pos)
	{
		if (m_iAiCount > m_iMaxAICount)
			return null;
		
		SCR_AIGroup group = SCR_AIGroup.Cast(KSC_GameTools.SpawnGroupPrefab(prefabName, pos));
		BaseContainer container = group.GetPrefabData().GetPrefab();
		array<ResourceName> units;
		container.Get("m_aUnitPrefabSlots", units);			
		m_iAiCount += units.Count();
		return group;
	}
	
	//------------------------------------------------------------------------------------------------
	KSC_BaseTask GetNearestTask(vector pos)
	{
		float minDist = float.INFINITY;
		KSC_BaseTask nearestTask;
		
		foreach (KSC_BaseTask task : m_aTasks)
		{
			float dist = vector.DistanceXZ(pos, task.GetOrigin());
			
			if (dist < minDist)
			{
				nearestTask = task;
				minDist = dist;
			}
		}
		
		return nearestTask;
	}
	
	//------------------------------------------------------------------------------------------------
	void AddPositionToDefend(vector pos)
	{
		m_aPositionsToDefend.Insert(pos);
	}
	
	//------------------------------------------------------------------------------------------------
	void AddGroup(AIGroup group)
	{
		array<AIWaypoint> waypoints = {};
		group.GetWaypoints(waypoints);
				
		foreach (AIWaypoint waypoint : waypoints)
		{
			AddEntity(waypoint);
		}
		
		m_aEntities.Insert(group);

		if (Replication.IsServer() && group)
			DRO_HookGroupUnits(group);
	}
	
	//------------------------------------------------------------------------------------------------
	array<AIGroup> GetAllGroups()
	{
		return m_aAllGroups;
	}
	
	//------------------------------------------------------------------------------------------------
	void AddEntity(IEntity entity)
	{
		m_aEntities.Insert(entity);
		
		AIGroup group = AIGroup.Cast(entity);
		if (group)
			m_aAllGroups.Insert(group);
		
		ChimeraCharacter char = ChimeraCharacter.Cast(entity);
		if (char)
			m_aAllGroups.Insert(KSC_GroupHelper.GetGroup(char));

		if (!Replication.IsServer() || !entity)
			return;

		SCR_AIGroup scrGroup = SCR_AIGroup.Cast(entity);
		if (scrGroup)
		{
			DRO_HookGroupUnits(scrGroup);
			return;
		}

		SCR_ChimeraCharacter scrChar = SCR_ChimeraCharacter.Cast(entity);
		if (scrChar)
			DRO_RegisterUnitForIntel(scrChar);
	}
	
	//------------------------------------------------------------------------------------------------
	array<ref Tuple2<Turret, AIGroup>> GetMortars()
	{
		return m_aMortars;
	}
	
	//------------------------------------------------------------------------------------------------
	array<AIGroup> GetQRFGroups()
	{
		return m_aQRFGroups;
	}
	
	//------------------------------------------------------------------------------------------------
	IEntity SpawnInRandomFlatSlot(ResourceName prefabName, EEditableEntityLabel slotLabel = EEditableEntityLabel.SLOT_FLAT_SMALL, bool useNearestTaskDir = true)
	{
		vector pos;
		if (!GetRandomTerrainSlot(pos, slotLabel))
			return null;
		
		float dir;
		
		if (useNearestTaskDir)
		{
			KSC_BaseTask nearestTask = GetNearestTask(pos);
			if (!nearestTask)
				return null;
			
			float refDir = KSC_NumTools.WrapAngle((pos - nearestTask.GetOrigin()).ToYaw());
			float minDiff = float.INFINITY;
			
			for (int i = 0; i < 4; i++)
			{
				float otherDir = KSC_NumTools.WrapAngle(pos[1] + 90 * i);
				float diff = Math.AbsFloat(otherDir - refDir);
				
				if (diff < minDiff)
				{
					dir = otherDir;
					minDiff = diff;
				}
			}
		}
		else
		{
			dir = pos[1] + 90 * Math.RandomInt(0, 4);
		}
		 
		pos[1] = SCR_TerrainHelper.GetTerrainY(pos);
		IEntity structure = KSC_GameTools.SpawnStructurePrefab(prefabName, pos, dir);
		if (!structure)
			return null;
		
		float radius;
		s_mSlotRadii.Find(slotLabel, radius);
		array<IEntity> trees = {};
		KSC_WorldTools.GetEntitiesByType(trees, Tree, KSC_CircleArea(pos, radius));
		
		if (!trees.IsEmpty())
		{
			array<EntityID> treeIDs = {};
			treeIDs.Reserve(trees.Count());
			foreach (IEntity tree : trees)
			{
				treeIDs.Insert(tree.GetID());
			}
		
			ACE_LoadtimeEntityManager entityManager = ACE_LoadtimeEntityManager.GetInstance();
			if (entityManager)
				entityManager.DeleteEntitiesByIdGlobal(treeIDs);	
		}
		
		AddEntity(structure);
		return structure;
	}
	
	//------------------------------------------------------------------------------------------------
	IEntity SpawnInRandomRoadSlot(ResourceName prefabName, EEditableEntityLabel slotLabel = EEditableEntityLabel.SLOT_ROAD_MEDIUM, bool useNearestTaskDir = true)
	{
		vector pos;
		if (!GetRandomTerrainSlot(pos, slotLabel))
			return null;
		
		float dir;
		
		if (useNearestTaskDir)
		{
			KSC_BaseTask nearestTask = GetNearestTask(pos);
			if (!nearestTask)
				return null;
			
			float refDir = KSC_NumTools.WrapAngle((pos - nearestTask.GetOrigin()).ToYaw());
			float minDiff = float.INFINITY;
			
			for (int i = 0; i < 2; i++)
			{
				float otherDir = KSC_NumTools.WrapAngle(pos[1] + 180 * i);
				float diff = Math.AbsFloat(otherDir - refDir);
				
				if (diff < minDiff)
				{
					dir = otherDir;
					minDiff = diff;
				}
			}
		}
		else
		{
			dir = pos[1] + 180 * Math.RandomInt(0, 2);
		}
		
		pos[1] = SCR_TerrainHelper.GetTerrainY(pos);
		IEntity structure = KSC_GameTools.SpawnStructurePrefab(prefabName, pos, dir);
		if (!structure)
			return null;
		AddEntity(structure);
		return structure;
	}
	
	//------------------------------------------------------------------------------------------------
	bool GetRandomTerrainSlot(out vector slot, EEditableEntityLabel slotLabel, bool blockSlots = true)
	{
		array<vector> slots = {};
		if (!m_mTerrainSlots.Find(slotLabel, slots))
			return false;
		
		if (slots.IsEmpty())
			return false;
		
		slot = slots.GetRandomElement();
		
		if (blockSlots)
		{
			float radius;
			s_mSlotRadii.Find(slotLabel, radius);
			radius *= 2;
			
			foreach (array<vector> slots2 :  m_mTerrainSlots)
			{
				for (int i = slots2.Count() - 1; i >= 0; i--)
				{
					if (vector.DistanceXZ(slot, slots2[i]) < radius)
						slots2.Remove(i);
				}
			}
		}
		
		return true;
	}
	
	//------------------------------------------------------------------------------------------------
	void OnTaskStateChanged(SCR_Task task, SCR_ETaskState newState)
	{
		if (!m_aTasks.Contains(KSC_BaseTask.Cast(task)))
			return;
		
		if (newState != SCR_ETaskState.COMPLETED && newState != SCR_ETaskState.FAILED)
			return;
				
		// Reveal targets if intel was picked up
		if (KSC_PickUpItemTask.Cast(task))
			RevealEnemyPositions();			
		
		if (!AreAllTasksFinished())
			return;
		
		if (m_OnAllTasksFinished)
			m_OnAllTasksFinished.Invoke(this);
		
		for (int i = m_aEntities.Count() - 1; i >= 0; --i)
		{
			if (!AIWaypoint.Cast(m_aEntities[i]))
				continue;
			
			SCR_EntityHelper.DeleteEntityAndChildren(m_aEntities[i]);
			m_aEntities.Remove(i);
		}
		
		SCR_Task.GetOnTaskStateChanged().Remove(OnTaskStateChanged);
	}
	
	//------------------------------------------------------------------------------------------------
	void AddEnemyPositionToReveal(vector pos)
	{
		m_aEnemyPositionsToReveal.Insert(pos);
	}
	
	//------------------------------------------------------------------------------------------------
	void RevealEnemyPositions()
	{
		SCR_MapMarkerManagerComponent markerManager = SCR_MapMarkerManagerComponent.Cast(GetGame().GetGameMode().FindComponent(SCR_MapMarkerManagerComponent));
		if (!markerManager)
			return;
		
		foreach (vector pos : m_aEnemyPositionsToReveal)
		{
			SCR_MapMarkerBase marker = new SCR_MapMarkerBase();
			marker.SetType(SCR_EMapMarkerType.PLACED_CUSTOM);
			marker.SetIconEntry(SCR_EScenarioFrameworkMarkerCustom.MARK_QUESTION);
			marker.SetColorEntry(m_pFactionManager.GetMarkerCustomColorEntry(m_pFactionManager.GetEnemyFaction()));
			marker.SetWorldPos(pos[0], pos[2]);
			markerManager.InsertStaticMarker(marker, false, true);
			m_aMarkers.Insert(marker);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	ScriptInvoker<COE_AO> GetOnAllTasksFinished()
	{
		return m_OnAllTasksFinished;
	}
	
	//------------------------------------------------------------------------------------------------
	bool AreAllTasksFinished()
	{
		foreach (KSC_BaseTask task : m_aTasks)
		{
			if (!task)
				continue;

			SCR_ETaskState state = task.GetTaskState();
			if (state != SCR_ETaskState.COMPLETED && state != SCR_ETaskState.FAILED)
				return false;
		}
		
		return true;
	}
		
	//------------------------------------------------------------------------------------------------
	void ~COE_AO()
	{
		if (!Replication.IsServer())
			return;
		
		SCR_TaskSystem taskSystem = SCR_TaskSystem.GetInstance();
		if (taskSystem)
		{
			foreach (KSC_BaseTask task : m_aTasks)
			{
				if (!task)
					continue;
				
				SCR_ETaskState taskState = taskSystem.GetTaskState(task);
				if ((taskState == SCR_ETaskState.CREATED) || (taskState == SCR_ETaskState.ASSIGNED))
					taskSystem.SetTaskState(task, SCR_ETaskState.CANCELLED);
				
				SCR_EntityHelper.DeleteEntityAndChildren(task);
			}
		}
		
		foreach (IEntity entity : m_aEntities)
		{
			SCR_EntityHelper.DeleteEntityAndChildren(entity);
		}
		
		if (!GetGame())
			return;

		BaseGameMode gm = GetGame().GetGameMode();
		if (!gm)
			return;

		SCR_MapMarkerManagerComponent markerManager = SCR_MapMarkerManagerComponent.Cast(gm.FindComponent(SCR_MapMarkerManagerComponent));
		if (!markerManager)
			return;
				
		foreach (SCR_MapMarkerBase marker : m_aMarkers)
		{
			markerManager.RemoveStaticMarker(marker);
		}
	}

	//------------------------------------------------------------------------------------------------
	// DRO Search Zones & Intel
	//------------------------------------------------------------------------------------------------
	protected void DRO_HookGroupUnits(notnull AIGroup group)
	{
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			if (!agent)
				continue;

			SCR_ChimeraCharacter char = SCR_ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (char)
				DRO_RegisterUnitForIntel(char);
		}

		SCR_AIGroup scrGroup = SCR_AIGroup.Cast(group);
		if (scrGroup)
			scrGroup.GetOnAgentAdded().Insert(DRO_OnGroupAgentAdded);
	}

	//------------------------------------------------------------------------------------------------
	protected void DRO_OnGroupAgentAdded(AIAgent agent)
	{
		if (!agent)
			return;

		SCR_ChimeraCharacter char = SCR_ChimeraCharacter.Cast(agent.GetControlledEntity());
		if (char)
			DRO_RegisterUnitForIntel(char);
	}

	//------------------------------------------------------------------------------------------------
	//! Attribue aléatoirement de l'intel aux ennemis de l'AO selon la probabilité configurée.
	protected void DRO_RegisterUnitForIntel(notnull SCR_ChimeraCharacter char)
	{
		if (EntityUtils.IsPlayer(char))
			return;

		SCR_CharacterControllerComponent ctrl = SCR_CharacterControllerComponent.Cast(char.GetCharacterController());
		if (!ctrl || ctrl.DRO_HasRegisteredAO())
			return;

		// Exclure les otages captifs
		if (ctrl.ACE_Captives_IsCaptive())
			return;

		if (m_pFactionManager && char.GetFaction())
		{
			Faction enemyFaction = m_pFactionManager.GetEnemyFaction();
			if (enemyFaction && char.GetFaction() != enemyFaction)
				return;
		}

		bool giveIntel = false;
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (cfg)
		{
			float chance = cfg.m_fDRO_CorpseIntelChance;
			if (Math.RandomFloat(0, 1) < chance)
				giveIntel = true;
		}

		ctrl.DRO_SetIntelData(this, giveIntel);
	}

	//------------------------------------------------------------------------------------------------
	//! Fait apparaître des objets de renseignement physiques dans les bâtiments/tentes de l'AO.
	protected void DRO_SpawnPhysicalIntel()
	{
		if (m_aDROTasks.IsEmpty())
			return;

		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!cfg)
			return;

		int minCount = cfg.m_iDRO_PhysicalIntelCountMin;
		int maxCount = Math.Max(minCount, cfg.m_iDRO_PhysicalIntelCountMax);
		int targetCount = Math.RandomIntInclusive(minCount, maxCount);
		if (targetCount <= 0)
			return;

		array<vector> spawnPositions = {};
		DRO_CollectIntelSpawnPositions(spawnPositions);

		if (spawnPositions.IsEmpty())
			return;

		COE_GameMode gameMode = COE_GameMode.GetInstance();
		int spawned = 0;
		while (spawned < targetCount && !spawnPositions.IsEmpty())
		{
			int idx = spawnPositions.GetRandomIndex();
			vector pos = spawnPositions[idx];
			spawnPositions.Remove(idx);

			// Plaque le dossier sur la surface (table ou plancher) et empêche tout spawn sous le terrain
			TraceParam trace = new TraceParam();
			trace.Start = pos + Vector(0, 0.25, 0);
			trace.End = pos - Vector(0, 2.0, 0);
			trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
			float hitFrac = GetGame().GetWorld().TraceMove(trace, null);
			if (hitFrac < 1.0)
			{
				pos = trace.Start + (trace.End - trace.Start) * hitFrac + Vector(0, 0.005, 0);
			}
			else
			{
				float groundY = SCR_TerrainHelper.GetTerrainY(pos);
				if (pos[1] < groundY)
					pos[1] = groundY + 0.005;
			}

			ResourceName prefab = "{1B7510AB757046FA}Prefabs/DRO/COE_DRO_IntelFolder.et";
			if (gameMode)
				prefab = gameMode.DRO_GetRandomIntelPrefab();

			IEntity intelObj = KSC_GameTools.SpawnPrefab(prefab, pos, Math.RandomFloat(0, 360));
			if (!intelObj)
				continue;

			Physics phys = intelObj.GetPhysics();
			if (phys)
				phys.SetActive(ActiveState.INACTIVE);

			COE_DRO_IntelObjectComponent intelComp = COE_DRO_IntelObjectComponent.Cast(intelObj.FindComponent(COE_DRO_IntelObjectComponent));
			if (intelComp)
				intelComp.SetOwnerAO(this);

			AddEntity(intelObj);
			spawned++;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Collecte des positions crédibles (tables dans bâtiments, intérieurs ROLE_SCOUT, tentes de l'AO).
	protected void DRO_CollectIntelSpawnPositions(out notnull array<vector> positions)
	{
		m_aDRO_ScannedBuildings = {};
		m_aDRO_ScannedTables = {};

		// 1. Bâtiments répertoriés dans l'AO (ROLE_SCOUT et autres bâtiments scannés)
		foreach (EEditableEntityLabel label, array<ref Tuple2<IEntity, array<ref PointInfo>>> entries : m_mBuildingSlots)
		{
			if (!entries)
				continue;

			foreach (Tuple2<IEntity, array<ref PointInfo>> entry : entries)
			{
				if (!entry || !entry.param1)
					continue;

				if (!m_aDRO_ScannedBuildings.Contains(entry.param1))
				{
					m_aDRO_ScannedBuildings.Insert(entry.param1);
					DRO_FindTablesInStructure(entry.param1);
				}
			}
		}

		// 2. Recherche plus large de bâtiments et tables dans le polygone de l'AO si besoin
		if (m_aDRO_ScannedTables.IsEmpty() && m_Area)
		{
			vector mins, maxs;
			m_Area.GetBoundBox(mins, maxs);
			GetGame().GetWorld().QueryEntitiesByAABB(mins, maxs, DRO_QueryBuildingForIntelCallback);

			foreach (IEntity building : m_aDRO_ScannedBuildings)
			{
				DRO_FindTablesInStructure(building);
			}
		}

		// 3. Tentes / compositions déjà spawnées dans l'AO
		foreach (IEntity ent : m_aEntities)
		{
			if (!ent)
				continue;

			array<IEntity> compTables = {};
			KSC_CompositionHelper.GetChildrenByXobSubstring(ent, "Table", compTables);
			KSC_CompositionHelper.GetChildrenByXobSubstring(ent, "Desk", compTables);
			m_aDRO_ScannedTables.InsertAll(compTables);
		}

		foreach (IEntity table : m_aDRO_ScannedTables)
		{
			if (!table)
				continue;

			vector mins, maxs;
			table.GetWorldBounds(mins, maxs);
			positions.Insert(Vector((maxs[0] + mins[0]) * 0.5, maxs[1] + 0.08, (maxs[2] + mins[2]) * 0.5));
		}

		// Repli sur les positions intérieures de bâtiments si aucune table n'a été trouvée
		if (positions.IsEmpty())
		{
			array<ref Tuple2<IEntity, array<ref PointInfo>>> scoutEntries;
			if (m_mBuildingSlots.Find(EEditableEntityLabel.ROLE_SCOUT, scoutEntries) && scoutEntries)
			{
				foreach (Tuple2<IEntity, array<ref PointInfo>> entry : scoutEntries)
				{
					if (!entry || !entry.param1 || !entry.param2 || entry.param2.IsEmpty())
						continue;

					PointInfo pt = entry.param2.GetRandomElement();
					pt.Init(entry.param1);
					vector transform[4];
					pt.GetWorldTransform(transform);
					positions.Insert(transform[3]);
				}
			}
		}

		// Repli camp en pleine nature : autour des tentes et fortifications de l'AO
		if (positions.IsEmpty())
		{
			foreach (vector campPos : m_aPositionsToDefend)
			{
				float angle = Math.RandomFloat(0, Math.PI2);
				float dist = Math.RandomFloat(1.0, 2.5);
				vector p = campPos + Vector(Math.Cos(angle) * dist, 0, Math.Sin(angle) * dist);
				p[1] = SCR_TerrainHelper.GetTerrainY(p);
				positions.Insert(p);
			}

			foreach (vector fortPos : m_aEnemyPositionsToReveal)
			{
				float angle = Math.RandomFloat(0, Math.PI2);
				float dist = Math.RandomFloat(1.0, 2.5);
				vector p = fortPos + Vector(Math.Cos(angle) * dist, 0, Math.Sin(angle) * dist);
				p[1] = SCR_TerrainHelper.GetTerrainY(p);
				positions.Insert(p);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool DRO_QueryBuildingForIntelCallback(IEntity entity)
	{
		if (!entity || entity.GetParent())
			return true;

		VObject vObject = entity.GetVObject();
		if (!vObject)
			return true;

		ResourceName xobName = vObject.GetResourceName();
		xobName.ToLower();
		if (xobName.IndexOf("structures/") < 0 && xobName.IndexOf("building") < 0)
			return true;

		if (m_Area && !m_Area.IsPointInArea(entity.GetOrigin()))
			return true;

		if (!m_aDRO_ScannedBuildings.Contains(entity))
			m_aDRO_ScannedBuildings.Insert(entity);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void DRO_FindTablesInStructure(notnull IEntity structure)
	{
		vector mins, maxs;
		structure.GetBounds(mins, maxs);
		vector transform[4];
		structure.GetWorldTransform(transform);
		GetGame().GetWorld().QueryEntitiesByOBB(mins, maxs, transform, DRO_QueryTablesCallback);
	}

	//------------------------------------------------------------------------------------------------
	protected bool DRO_QueryTablesCallback(IEntity entity)
	{
		VObject vObject = entity.GetVObject();
		if (!vObject)
			return true;

		ResourceName xobName = vObject.GetResourceName();
		xobName.ToLower();
		if (xobName.IndexOf("table") >= 0 || xobName.IndexOf("desk") >= 0)
		{
			if (!m_aDRO_ScannedTables.Contains(entity))
				m_aDRO_ScannedTables.Insert(entity);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Déclenché côté serveur lorsqu'un joueur obtient une intel (corps ou objet physique).
	//! Sélectionne aléatoirement une tâche active encore non confirmée de cette AO et réduit sa zone.
	bool DRO_OnIntelCollected(vector sourcePos, float bonusReduction = 0.0, IEntity collector = null)
	{
		if (!Replication.IsServer())
			return false;

		array<KSC_SubjectBaseTask> candidates = {};
		foreach (KSC_SubjectBaseTask task : m_aDROTasks)
		{
			if (!task || task.DRO_IsTargetConfirmed())
				continue;

			SCR_ETaskState state = task.GetTaskState();
			if (state == SCR_ETaskState.COMPLETED || state == SCR_ETaskState.FAILED || state == SCR_ETaskState.CANCELLED)
				continue;

			candidates.Insert(task);
		}

		if (candidates.IsEmpty())
		{
			COE_GameMode gameMode = COE_GameMode.GetInstance();
			if (gameMode && collector)
				gameMode.DRO_NotifyPlayerEntity(collector, "Intel analyzed, but all sector targets are already located.");
			return false;
		}

		KSC_SubjectBaseTask chosenTask = candidates.GetRandomElement();
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		float reduction = 0.40 + bonusReduction;
		float minRadius = 40.0;
		bool pinpointAtMin = false;

		if (cfg)
		{
			reduction = cfg.m_fDRO_RadiusReductionFactor + bonusReduction;
			minRadius = cfg.m_fDRO_MinSearchRadius;
			pinpointAtMin = cfg.m_bDRO_PinpointAtMinRadius;
		}

		return chosenTask.DRO_ApplyIntelReduction(reduction, minRadius, pinpointAtMin);
	}
}
