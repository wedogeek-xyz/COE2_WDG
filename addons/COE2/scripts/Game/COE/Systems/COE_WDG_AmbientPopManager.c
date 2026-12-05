//------------------------------------------------------------------------------------------------
//! État persistant et entités streamées d'une zone ambiante (AO sans objectif).
//------------------------------------------------------------------------------------------------
class COE_WDG_AmbientZone
{
	protected KSC_Location m_pLocation;

	// État persistant (mémorisé entre despawn et respawn)
	protected bool m_bInitialized = false;
	protected bool m_bCleared = false;
	protected bool m_bHasRoadblockPlan = false;
	protected bool m_bHasRoadblockSlot = false;
	protected vector m_vRoadblockPos = vector.Zero;
	protected float m_fRoadblockDir = 0;
	protected EEditableEntityLabel m_eRoadblockSlotLabel = EEditableEntityLabel.SLOT_ROAD_SMALL;
	protected ResourceName m_sRoadblockPrefab;

	protected ref array<ResourceName> m_aBivouacPrefabs = {};
	protected ref array<vector> m_aBivouacPositions = {};
	protected ref array<float> m_aBivouacDirs = {};

	protected int m_iSurvivingDefenders = -1; // -1 = jamais encore compté (plein effectif)
	protected int m_iSurvivingPatrol = -1;

	// État live (uniquement quand la zone est streamée)
	protected bool m_bActive = false;
	protected bool m_bLockedByMission = false;
	protected float m_fLastReactionTime = -999.0;
	protected bool m_bReinforcementDispatched = false;

	protected ref array<IEntity> m_aEntities = {};
	protected ref array<SCR_AIGroup> m_aDefenderGroups = {};
	protected ref array<SCR_AIGroup> m_aPatrolGroups = {};

	//------------------------------------------------------------------------------------------------
	void COE_WDG_AmbientZone(KSC_Location location)
	{
		m_pLocation = location;
	}

	//------------------------------------------------------------------------------------------------
	KSC_Location GetLocation()
	{
		return m_pLocation;
	}

	//------------------------------------------------------------------------------------------------
	vector GetCenter()
	{
		if (m_pLocation)
			return m_pLocation.m_vCenter;

		return vector.Zero;
	}

	//------------------------------------------------------------------------------------------------
	bool IsActive()
	{
		return m_bActive;
	}

	//------------------------------------------------------------------------------------------------
	bool IsCleared()
	{
		return m_bCleared;
	}

	//------------------------------------------------------------------------------------------------
	bool IsLockedByMission()
	{
		return m_bLockedByMission;
	}

	//------------------------------------------------------------------------------------------------
	void SetLockedByMission(bool locked)
	{
		m_bLockedByMission = locked;
	}

	//------------------------------------------------------------------------------------------------
	bool HasDispatchedReinforcement()
	{
		return m_bReinforcementDispatched;
	}

	//------------------------------------------------------------------------------------------------
	float GetLastReactionTime()
	{
		return m_fLastReactionTime;
	}

	//------------------------------------------------------------------------------------------------
	void MarkReactionTime(float nowSeconds)
	{
		m_fLastReactionTime = nowSeconds;
	}

	//------------------------------------------------------------------------------------------------
	void MarkReinforcementDispatched(float nowSeconds)
	{
		m_bReinforcementDispatched = true;
		m_fLastReactionTime = nowSeconds;
	}

	//------------------------------------------------------------------------------------------------
	//! Réinitialise complètement la mémoire de la zone (entre deux opérations / changement de faction).
	void ResetState()
	{
		Despawn(false);
		m_bInitialized = false;
		m_bCleared = false;
		m_bHasRoadblockPlan = false;
		m_bHasRoadblockSlot = false;
		m_sRoadblockPrefab = string.Empty;
		m_aBivouacPrefabs.Clear();
		m_aBivouacPositions.Clear();
		m_aBivouacDirs.Clear();
		m_iSurvivingDefenders = -1;
		m_iSurvivingPatrol = -1;
		m_fLastReactionTime = -999.0;
		m_bReinforcementDispatched = false;
	}

	//------------------------------------------------------------------------------------------------
	//! Fait apparaître la garnison légère (barrage routier optionnel + défense + patrouille) côté serveur.
	bool Spawn(COE_GameMode gameMode, COE_FactionManager factionManager)
	{
		if (!Replication.IsServer() || m_bActive || m_bCleared || m_bLockedByMission || !m_pLocation || !gameMode || !factionManager)
			return false;

		Faction enemyFaction = factionManager.GetEnemyFaction();
		if (!enemyFaction)
			return false;

		// Première visite : décide du barrage routier ou du bivouac (si zone hors ville)
		COE_EWDGWildernessStyle wildStyle = COE_EWDGWildernessStyle.LIGHT_CAMP;
		bool isWilderness = gameMode.IsWildernessLocation(m_pLocation, wildStyle);

		if (!m_bInitialized)
		{
			m_bInitialized = true;
			if (isWilderness)
				PlanWildernessBivouac(gameMode, factionManager, enemyFaction, wildStyle);
			else
				PlanRoadblock(gameMode, factionManager, enemyFaction);
		}

		// 1. Structure légère : barrage routier (villes) ou bivouac/avant-poste (hors villes)
		vector defendAnchor = m_pLocation.m_vCenter;
		bool hasStructure = false;

		if (isWilderness && !m_aBivouacPrefabs.IsEmpty())
		{
			for (int i = 0; i < m_aBivouacPrefabs.Count(); i++)
			{
				IEntity campStruct = KSC_GameTools.SpawnStructurePrefab(m_aBivouacPrefabs[i], m_aBivouacPositions[i], m_aBivouacDirs[i]);
				if (!campStruct)
					continue;

				ClearTreesNearPosition(m_aBivouacPositions[i], 8.0);
				m_aEntities.Insert(campStruct);
				if (!hasStructure)
				{
					defendAnchor = campStruct.GetOrigin();
					hasStructure = true;
				}
			}
		}
		else if (m_bHasRoadblockPlan && m_bHasRoadblockSlot && !m_sRoadblockPrefab.IsEmpty())
		{
			IEntity roadblock = KSC_GameTools.SpawnStructurePrefab(m_sRoadblockPrefab, m_vRoadblockPos, m_fRoadblockDir);
			if (roadblock)
			{
				m_aEntities.Insert(roadblock);
				defendAnchor = roadblock.GetOrigin();
				hasStructure = true;
			}
		}

		// Récupère les groupes d'infanterie légers de la faction ennemie
		array<ResourceName> smallGroups = {};
		factionManager.GetFactionEntityListWithLabel(enemyFaction, EEntityCatalogType.GROUP, EEditableEntityLabel.GROUPSIZE_SMALL, smallGroups);
		if (smallGroups.IsEmpty())
			factionManager.GetFactionEntityListWithLabel(enemyFaction, EEntityCatalogType.GROUP, EEditableEntityLabel.ENTITYTYPE_GROUP, smallGroups);

		if (smallGroups.IsEmpty())
			return false;

		// 2. Escouade de défense (poste de contrôle / bivouac ou centre de la zone)
		if (m_iSurvivingDefenders != 0)
		{
			vector defSpawnPos = defendAnchor;
			SCR_WorldTools.FindEmptyTerrainPosition(defSpawnPos, defendAnchor, 12);
			defSpawnPos[1] = SCR_TerrainHelper.GetTerrainY(defSpawnPos);

			SCR_AIGroup defGroup = SCR_AIGroup.Cast(KSC_GameTools.SpawnGroupPrefab(smallGroups.GetRandomElement(), defSpawnPos));
			if (defGroup)
			{
				if (hasStructure)
					KSC_AITasks.Defend(defGroup, defendAnchor, 18);
				else if (m_pLocation.m_Area)
					KSC_AITasks.Defend(defGroup, m_pLocation.m_Area);
				else
					KSC_AITasks.Defend(defGroup, defendAnchor, 35);

				RegisterGroup(defGroup, true);
			}
		}

		// 3. Escouade de patrouille mobile (à pied dans la zone)
		if (m_iSurvivingPatrol != 0)
		{
			vector patSpawnPos = m_pLocation.m_vCenter;
			SCR_WorldTools.FindEmptyTerrainPosition(patSpawnPos, m_pLocation.m_vCenter, 20);
			patSpawnPos[1] = SCR_TerrainHelper.GetTerrainY(patSpawnPos);

			SCR_AIGroup patGroup = SCR_AIGroup.Cast(KSC_GameTools.SpawnGroupPrefab(smallGroups.GetRandomElement(), patSpawnPos));
			if (patGroup)
			{
				KSC_CircleArea patrolArea = KSC_CircleArea(m_pLocation.m_vCenter, 180.0);
				KSC_AITasks.Patrol(patGroup, patrolArea);
				RegisterGroup(patGroup, false);
			}
		}

		m_bActive = true;
		m_bReinforcementDispatched = false;

		if (m_iSurvivingDefenders > 0 || m_iSurvivingPatrol > 0)
			GetGame().GetCallqueue().CallLater(TrimSpawnedGroups, 600, false);

		Print(string.Format("[COE_WDG] Zone ambiante activée : %1 (structure=%2, horsVille=%3)", m_pLocation.m_sName, hasStructure, isWilderness), LogLevel.NORMAL);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Désactive et supprime toutes les entités de la zone (en mémorisant les survivants si demandé).
	void Despawn(bool saveLosses = true)
	{
		if (!m_bActive)
			return;

		if (GetGame())
			GetGame().GetCallqueue().Remove(TrimSpawnedGroups);

		if (saveLosses && Replication.IsServer())
		{
			int aliveDef = CountAliveInGroups(m_aDefenderGroups);
			int alivePat = CountAliveInGroups(m_aPatrolGroups);

			m_iSurvivingDefenders = aliveDef;
			m_iSurvivingPatrol = alivePat;

			if (aliveDef <= 0 && alivePat <= 0)
				m_bCleared = true;

			if (m_pLocation)
				Print(string.Format("[COE_WDG] Zone ambiante désactivée : %1 (survivants def=%2, pat=%3, nettoyée=%4)", m_pLocation.m_sName, aliveDef, alivePat, m_bCleared), LogLevel.NORMAL);
		}

		foreach (IEntity entity : m_aEntities)
		{
			if (entity)
				SCR_EntityHelper.DeleteEntityAndChildren(entity);
		}

		m_aEntities.Clear();
		m_aDefenderGroups.Clear();
		m_aPatrolGroups.Clear();
		m_bActive = false;
	}

	//------------------------------------------------------------------------------------------------
	//! Vérifie si un groupe de cette zone a détecté un joueur / un tir ennemi.
	bool FindActiveCombatContact(out vector contactPos)
	{
		if (!m_bActive)
			return false;

		if (CheckGroupsForContact(m_aDefenderGroups, contactPos))
			return true;

		if (CheckGroupsForContact(m_aPatrolGroups, contactPos))
			return true;

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Envoie les groupes mobiles (patrouilles) vers une position de combat, en laissant la défense en garde.
	bool RedirectPatrolToContact(vector contactPos)
	{
		if (!m_bActive || m_aPatrolGroups.IsEmpty())
			return false;

		bool redirected = false;
		foreach (SCR_AIGroup group : m_aPatrolGroups)
		{
			if (!group || CountAliveUnits(group) <= 0)
				continue;

			ClearGroupWaypoints(group);
			KSC_AITasks.Defend(group, contactPos, 40.0);
			TrackGroupWaypoints(group);
			redirected = true;
		}

		return redirected;
	}

	//------------------------------------------------------------------------------------------------
	protected void PlanRoadblock(COE_GameMode gameMode, COE_FactionManager factionManager, Faction enemyFaction)
	{
		// 60 % de chance d'avoir un petit barrage routier / poste de contrôle si un slot routier existe
		if (Math.RandomFloat(0, 1) > 0.60)
			return;

		KSC_WorldSlotsConfig slotsCfg = gameMode.KSC_GetWorldSlotsConfig();
		if (!slotsCfg || !m_pLocation || !m_pLocation.m_Area)
			return;

		array<EEditableEntityLabel> candidateLabels = {
			EEditableEntityLabel.SLOT_ROAD_SMALL,
			EEditableEntityLabel.SLOT_ROAD_MEDIUM
		};

		vector mins, maxs;
		m_pLocation.m_Area.GetBoundBox(mins, maxs);

		foreach (EEditableEntityLabel label : candidateLabels)
		{
			array<ResourceName> compEntries = {};
			factionManager.GetFactionEntityListWithLabel(enemyFaction, EEntityCatalogType.COMPOSITION, label, compEntries);
			if (compEntries.IsEmpty())
				continue;

			array<vector> foundSlots = {};
			foreach (KSC_TerrainSlotConfig cfgEntry : slotsCfg.m_mTerrainSlots)
			{
				if (!cfgEntry || cfgEntry.m_eLabel != label)
					continue;

				int rowCount = cfgEntry.m_mMatrix.GetRowIcs().Count();
				for (int i = 0; i < rowCount; i++)
				{
					float x = cfgEntry.m_mMatrix.GetRowIcs()[i];
					if (x < mins[0] || x > maxs[0])
						continue;

					float z = cfgEntry.m_mMatrix.GetColIcs()[i];
					if (z < mins[2] || z > maxs[2])
						continue;

					vector v = Vector(x, cfgEntry.m_mMatrix.GetData()[i], z);
					if (!m_pLocation.m_Area.IsPointInArea(v))
						continue;

					foundSlots.Insert(v);
				}
			}

			if (foundSlots.IsEmpty())
				continue;

			vector chosenSlot = foundSlots.GetRandomElement();
			float dir = chosenSlot[1] + 180.0 * Math.RandomInt(0, 2);
			chosenSlot[1] = SCR_TerrainHelper.GetTerrainY(chosenSlot);

			m_bHasRoadblockPlan = true;
			m_bHasRoadblockSlot = true;
			m_vRoadblockPos = chosenSlot;
			m_fRoadblockDir = dir;
			m_eRoadblockSlotLabel = label;
			m_sRoadblockPrefab = compEntries.GetRandomElement();
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Planifie un bivouac léger (1 tente + 1 fortification légère optionnelle sur FOB) pour une zone ambiante hors ville.
	protected void PlanWildernessBivouac(COE_GameMode gameMode, COE_FactionManager factionManager, Faction enemyFaction, COE_EWDGWildernessStyle style)
	{
		KSC_WorldSlotsConfig slotsCfg = gameMode.KSC_GetWorldSlotsConfig();
		if (!slotsCfg || !m_pLocation || !m_pLocation.m_Area)
			return;

		vector mins, maxs;
		m_pLocation.m_Area.GetBoundBox(mins, maxs);

		array<vector> flatSmallSlots = {};
		array<vector> flatMedSlots = {};

		foreach (KSC_TerrainSlotConfig cfgEntry : slotsCfg.m_mTerrainSlots)
		{
			if (!cfgEntry || !cfgEntry.m_mMatrix)
				continue;

			bool isSmall = (cfgEntry.m_eLabel == EEditableEntityLabel.SLOT_FLAT_SMALL);
			bool isMed = (cfgEntry.m_eLabel == EEditableEntityLabel.SLOT_FLAT_MEDIUM);
			if (!isSmall && !isMed)
				continue;

			int rowCount = cfgEntry.m_mMatrix.GetRowIcs().Count();
			for (int i = 0; i < rowCount; i++)
			{
				float x = cfgEntry.m_mMatrix.GetRowIcs()[i];
				if (x < mins[0] || x > maxs[0])
					continue;

				float z = cfgEntry.m_mMatrix.GetColIcs()[i];
				if (z < mins[2] || z > maxs[2])
					continue;

				vector v = Vector(x, cfgEntry.m_mMatrix.GetData()[i], z);
				if (!m_pLocation.m_Area.IsPointInArea(v))
					continue;

				if (isSmall)
					flatSmallSlots.Insert(v);
				else
					flatMedSlots.Insert(v);
			}
		}

		// 1. Tente de bivouac (faction ennemie ou repli FIA)
		array<ResourceName> tentEntries = {};
		array<Faction> factionsToConsider = {enemyFaction, factionManager.GetFactionByKey("FIA")};
		foreach (Faction faction : factionsToConsider)
		{
			if (!faction)
				continue;

			factionManager.GetFactionEntityListWithLabel(faction, EEntityCatalogType.COMPOSITION, EEditableEntityLabel.KSC_TRAIT_TENT, tentEntries);
			if (!tentEntries.IsEmpty())
				break;
		}

		vector tentPos = vector.Zero;
		bool hasTent = false;
		if (!tentEntries.IsEmpty())
		{
			vector rawSlot;
			bool gotSlot = false;
			if (!flatSmallSlots.IsEmpty())
			{
				rawSlot = flatSmallSlots.GetRandomElement();
				gotSlot = true;
			}
			else if (!flatMedSlots.IsEmpty())
			{
				rawSlot = flatMedSlots.GetRandomElement();
				gotSlot = true;
			}

			if (gotSlot)
			{
				float dir = rawSlot[1] + 90.0 * Math.RandomInt(0, 4);
				tentPos = Vector(rawSlot[0], SCR_TerrainHelper.GetTerrainY(rawSlot), rawSlot[2]);
				m_aBivouacPrefabs.Insert(tentEntries.GetRandomElement());
				m_aBivouacPositions.Insert(tentPos);
				m_aBivouacDirs.Insert(dir);
				hasTent = true;
			}
		}

		// 2. Petite fortification d'appui (systématique si pas de tente, ou en bonus sur les FOB)
		bool wantFort = (!hasTent || style == COE_EWDGWildernessStyle.FOB_FORTIFIED);
		if (!wantFort)
			return;

		array<ResourceName> fortEntries = {};
		factionManager.GetFactionEntityListWithLabels(enemyFaction, EEntityCatalogType.COMPOSITION,
			includedLabels: {EEditableEntityLabel.SLOT_FLAT_SMALL, EEditableEntityLabel.TRAIT_FORTIFICATION},
			excludedLabels: {EEditableEntityLabel.TRAIT_MORTAR},
		fortEntries);

		if (fortEntries.IsEmpty())
			return;

		array<vector> candidateSlots = {};
		foreach (vector s : flatSmallSlots)
		{
			if (!hasTent || vector.DistanceSqXZ(s, tentPos) >= 256.0) // >= 16 m de la tente
				candidateSlots.Insert(s);
		}
		if (candidateSlots.IsEmpty())
		{
			foreach (vector s : flatMedSlots)
			{
				if (!hasTent || vector.DistanceSqXZ(s, tentPos) >= 256.0)
					candidateSlots.Insert(s);
			}
		}

		if (candidateSlots.IsEmpty())
			return;

		vector fortRaw = candidateSlots.GetRandomElement();
		float fortDir = fortRaw[1] + 90.0 * Math.RandomInt(0, 4);
		vector fortPos = Vector(fortRaw[0], SCR_TerrainHelper.GetTerrainY(fortRaw), fortRaw[2]);

		m_aBivouacPrefabs.Insert(fortEntries.GetRandomElement());
		m_aBivouacPositions.Insert(fortPos);
		m_aBivouacDirs.Insert(fortDir);
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearTreesNearPosition(vector pos, float radius)
	{
		array<IEntity> trees = {};
		KSC_WorldTools.GetEntitiesByType(trees, Tree, KSC_CircleArea(pos, radius));
		if (trees.IsEmpty())
			return;

		array<EntityID> treeIDs = {};
		treeIDs.Reserve(trees.Count());
		foreach (IEntity tree : trees)
		{
			if (tree)
				treeIDs.Insert(tree.GetID());
		}

		ACE_LoadtimeEntityManager entityManager = ACE_LoadtimeEntityManager.GetInstance();
		if (entityManager)
			entityManager.DeleteEntitiesByIdGlobal(treeIDs);
	}

	//------------------------------------------------------------------------------------------------
	protected void RegisterGroup(SCR_AIGroup group, bool isDefender)
	{
		if (!group)
			return;

		m_aEntities.Insert(group);
		TrackGroupWaypoints(group);

		if (isDefender)
			m_aDefenderGroups.Insert(group);
		else
			m_aPatrolGroups.Insert(group);
	}

	//------------------------------------------------------------------------------------------------
	protected void TrackGroupWaypoints(SCR_AIGroup group)
	{
		if (!group)
			return;

		array<AIWaypoint> wps = {};
		group.GetWaypoints(wps);
		foreach (AIWaypoint wp : wps)
		{
			if (wp && !m_aEntities.Contains(wp))
				m_aEntities.Insert(wp);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearGroupWaypoints(SCR_AIGroup group)
	{
		if (!group)
			return;

		array<AIWaypoint> wps = {};
		group.GetWaypoints(wps);
		foreach (AIWaypoint wp : wps)
		{
			if (!wp)
				continue;

			group.RemoveWaypoint(wp);
			m_aEntities.RemoveItem(wp);
			SCR_EntityHelper.DeleteEntityAndChildren(wp);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void TrimSpawnedGroups()
	{
		if (!Replication.IsServer() || !m_bActive)
			return;

		if (m_iSurvivingDefenders > 0 && !m_aDefenderGroups.IsEmpty())
			TrimGroupUnits(m_aDefenderGroups[0], m_iSurvivingDefenders);

		if (m_iSurvivingPatrol > 0 && !m_aPatrolGroups.IsEmpty())
			TrimGroupUnits(m_aPatrolGroups[0], m_iSurvivingPatrol);
	}

	//------------------------------------------------------------------------------------------------
	protected void TrimGroupUnits(SCR_AIGroup group, int targetCount)
	{
		if (!group || targetCount < 0)
			return;

		array<SCR_ChimeraCharacter> units = KSC_GroupHelper.GetUnits(group);
		if (!units)
			return;

		for (int i = units.Count() - 1; i >= targetCount; i--)
		{
			if (units[i])
				SCR_EntityHelper.DeleteEntityAndChildren(units[i]);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected int CountAliveInGroups(array<SCR_AIGroup> groups)
	{
		int total = 0;
		if (!groups)
			return 0;

		foreach (SCR_AIGroup group : groups)
		{
			total += CountAliveUnits(group);
		}
		return total;
	}

	//------------------------------------------------------------------------------------------------
	protected int CountAliveUnits(SCR_AIGroup group)
	{
		if (!group)
			return 0;

		int alive = 0;
		array<SCR_ChimeraCharacter> units = KSC_GroupHelper.GetUnits(group);
		if (!units)
			return 0;

		foreach (SCR_ChimeraCharacter unit : units)
		{
			if (!unit)
				continue;

			CharacterControllerComponent ctrl = unit.GetCharacterController();
			if (ctrl && ctrl.GetLifeState() == ECharacterLifeState.ALIVE)
				alive++;
		}
		return alive;
	}

	//------------------------------------------------------------------------------------------------
	protected bool CheckGroupsForContact(array<SCR_AIGroup> groups, out vector contactPos)
	{
		if (!groups)
			return false;

		foreach (SCR_AIGroup group : groups)
		{
			if (!group)
				continue;

			SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(group.FindComponent(SCR_AIGroupUtilityComponent));
			if (!utility || !utility.m_Perception || !utility.m_Perception.m_aTargets || utility.m_Perception.m_aTargets.IsEmpty())
				continue;

			if (utility.m_Perception.m_aTargetEntities && !utility.m_Perception.m_aTargetEntities.IsEmpty() && utility.m_Perception.m_aTargetEntities[0])
			{
				contactPos = utility.m_Perception.m_aTargetEntities[0].GetOrigin();
				return true;
			}

			contactPos = group.GetOrigin();
			return true;
		}
		return false;
	}
}

//------------------------------------------------------------------------------------------------
//! Gestionnaire serveur de peuplement ambiant (AO sans objectif) :
//! - Streaming par proximité autour des joueurs avec hystérésis (+300 m) et plafond max de zones actives
//! - Exclusion automatique de la base principale (~700 m) et des AO de mission actives
//! - Persistance des pertes entre despawn et retour des joueurs
//! - Réactivité locale et entraide légère depuis les zones ambiantes voisines (< 700 m)
//------------------------------------------------------------------------------------------------
class COE_WDG_AmbientPopManager
{
	protected static const float UPDATE_INTERVAL_MS = 3000.0;
	protected static const float MAIN_BASE_SAFE_RADIUS = 700.0;
	protected static const float DESPAWN_HYSTERESIS = 300.0;
	protected static const float NEIGHBOR_SUPPORT_RADIUS = 700.0;
	protected static const float REACTION_COOLDOWN_SEC = 50.0;

	protected ref array<ref COE_WDG_AmbientZone> m_aZones = {};
	protected bool m_bRunning = false;
	protected Faction m_pLastEnemyFaction;

	//------------------------------------------------------------------------------------------------
	void Start()
	{
		if (!Replication.IsServer() || m_bRunning)
			return;

		BuildZonePool();
		m_bRunning = true;

		COE_FactionManager factionMgr = COE_FactionManager.Cast(GetGame().GetFactionManager());
		if (factionMgr)
			m_pLastEnemyFaction = factionMgr.GetEnemyFaction();

		GetGame().GetCallqueue().CallLater(UpdateTick, UPDATE_INTERVAL_MS, true);
		Print(string.Format("[COE_WDG] AmbientPopManager démarré (%1 localités candidates).", m_aZones.Count()), LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	void Stop()
	{
		if (!m_bRunning)
			return;

		m_bRunning = false;

		if (GetGame())
			GetGame().GetCallqueue().Remove(UpdateTick);

		DespawnAllZones(false);
	}

	//------------------------------------------------------------------------------------------------
	//! Appelé avant la génération d'une AO de mission afin de libérer la zone et éviter tout doublon.
	void OnMissionAOStarting(KSC_Location missionLocation)
	{
		if (!Replication.IsServer() || !missionLocation)
			return;

		foreach (COE_WDG_AmbientZone zone : m_aZones)
		{
			if (!zone || zone.GetLocation() != missionLocation)
				continue;

			zone.Despawn(false);
			zone.SetLockedByMission(true);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Appelé lors de la fin/annulation des AO : libère et réinitialise les pertes mémorisées.
	void ResetAllZones()
	{
		if (!Replication.IsServer())
			return;

		foreach (COE_WDG_AmbientZone zone : m_aZones)
		{
			if (!zone)
				continue;

			zone.SetLockedByMission(false);
			zone.ResetState();
		}
	}

	//------------------------------------------------------------------------------------------------
	void DespawnAllZones(bool saveLosses = true)
	{
		foreach (COE_WDG_AmbientZone zone : m_aZones)
		{
			if (zone && zone.IsActive())
				zone.Despawn(saveLosses);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildZonePool()
	{
		m_aZones.Clear();

		COE_GameMode gameMode = COE_GameMode.GetInstance();
		if (!gameMode)
			return;

		array<ref KSC_Location> locations = gameMode.GetAvailableLocations();
		if (!locations)
			return;

		vector mainBasePos = gameMode.GetMainBasePos();
		float safeSq = MAIN_BASE_SAFE_RADIUS * MAIN_BASE_SAFE_RADIUS;

		foreach (KSC_Location loc : locations)
		{
			if (!loc)
				continue;

			// Zone tampon autour de la base principale
			if (mainBasePos != vector.Zero && vector.DistanceSqXZ(loc.m_vCenter, mainBasePos) < safeSq)
				continue;

			m_aZones.Insert(new COE_WDG_AmbientZone(loc));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateTick()
	{
		if (!Replication.IsServer() || !m_bRunning)
			return;

		COE_GameMode gameMode = COE_GameMode.GetInstance();
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		COE_FactionManager factionMgr = COE_FactionManager.Cast(GetGame().GetFactionManager());
		if (!gameMode || !cfg || !factionMgr)
			return;

		// Si la fonctionnalité est désactivée à chaud dans Scenario properties, on despawn proprement
		if (!cfg.m_bAmbientPopEnabled || cfg.m_iAmbientMaxZones <= 0)
		{
			DespawnAllZones(true);
			return;
		}

		// Si la faction ennemie change en INTERMISSION, on réinitialise pour spawner la nouvelle faction
		Faction currentEnemy = factionMgr.GetEnemyFaction();
		if (!currentEnemy)
			return;

		if (m_pLastEnemyFaction && m_pLastEnemyFaction != currentEnemy)
		{
			m_pLastEnemyFaction = currentEnemy;
			ResetAllZones();
		}
		else if (!m_pLastEnemyFaction)
		{
			m_pLastEnemyFaction = currentEnemy;
		}

		// Si le pool n'était pas encore prêt au démarrage, on le construit maintenant
		if (m_aZones.IsEmpty())
			BuildZonePool();

		// Récupère les positions des joueurs vivants
		array<vector> playerPositions = {};
		CollectPlayerPositions(playerPositions);
		if (playerPositions.IsEmpty())
			return;

		float activateRadius = cfg.m_fAmbientActivationRadius;
		float deactivateRadius = activateRadius + DESPAWN_HYSTERESIS;
		float activateSq = activateRadius * activateRadius;
		float deactivateSq = deactivateRadius * deactivateRadius;

		// 1. Synchronise les verrous d'AO actives et despawn les zones trop éloignées (avec hystérésis)
		int activeCount = 0;
		foreach (COE_WDG_AmbientZone zone : m_aZones)
		{
			if (!zone)
				continue;

			bool isMissionAO = IsLocationUsedByActiveMission(gameMode, zone.GetLocation());
			zone.SetLockedByMission(isMissionAO);

			if (isMissionAO && zone.IsActive())
			{
				zone.Despawn(false);
				continue;
			}

			if (!zone.IsActive())
				continue;

			float minDistSq = GetMinPlayerDistanceSq(zone.GetCenter(), playerPositions);
			if (minDistSq > deactivateSq)
			{
				zone.Despawn(true);
				continue;
			}

			activeCount++;
		}

		// 2. Si le plafond max a été abaissé à chaud, despawn les zones actives les plus éloignées
		while (activeCount > cfg.m_iAmbientMaxZones)
		{
			COE_WDG_AmbientZone farthestZone = FindFarthestActiveZone(playerPositions);
			if (!farthestZone)
				break;

			farthestZone.Despawn(true);
			activeCount--;
		}

		// 3. Stream les zones candidates les plus proches dans le rayon d'activation jusqu'au plafond
		while (activeCount < cfg.m_iAmbientMaxZones)
		{
			COE_WDG_AmbientZone bestCandidate = FindClosestEligibleZone(playerPositions, activateSq);
			if (!bestCandidate)
				break;

			if (!bestCandidate.Spawn(gameMode, factionMgr))
				break;

			activeCount++;
		}

		// 4. Réactivité locale & entraide voisine légère sur détection de contact / tirs
		ProcessCombatReactivity(gameMode);
	}

	//------------------------------------------------------------------------------------------------
	protected void ProcessCombatReactivity(COE_GameMode gameMode)
	{
		float nowSec = GetGame().GetWorld().GetWorldTime() * 0.001;
		float neighborRadiusSq = NEIGHBOR_SUPPORT_RADIUS * NEIGHBOR_SUPPORT_RADIUS;

		// A. Contacts détectés dans les zones ambiantes actives
		foreach (COE_WDG_AmbientZone zone : m_aZones)
		{
			if (!zone || !zone.IsActive())
				continue;

			vector contactPos;
			if (!zone.FindActiveCombatContact(contactPos))
				continue;

			// Réaction locale des patrouilles de la zone (la défense reste en garde)
			if (nowSec - zone.GetLastReactionTime() >= REACTION_COOLDOWN_SEC)
			{
				if (zone.RedirectPatrolToContact(contactPos))
					zone.MarkReactionTime(nowSec);
			}

			// Entraide voisine légère depuis la zone ambiante active la plus proche (< 700 m)
			DispatchNearestNeighborSupport(zone, contactPos, neighborRadiusSq, nowSec);
		}

		// B. Contacts détectés dans une AO de mission active -> une zone ambiante voisine proche peut détacher sa patrouille
		array<COE_AO> missionAOs = gameMode.GetCurrentAOs();
		if (!missionAOs)
			return;

		foreach (COE_AO ao : missionAOs)
		{
			if (!ao)
				continue;

			vector aoContactPos;
			if (!FindMissionAOContact(ao, aoContactPos))
				continue;

			DispatchNearestNeighborSupport(null, aoContactPos, neighborRadiusSq, nowSec);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void DispatchNearestNeighborSupport(COE_WDG_AmbientZone sourceZone, vector contactPos, float maxDistSq, float nowSec)
	{
		COE_WDG_AmbientZone closestNeighbor;
		float bestDistSq = maxDistSq;

		foreach (COE_WDG_AmbientZone candidate : m_aZones)
		{
			if (!candidate || candidate == sourceZone || !candidate.IsActive())
				continue;

			if (candidate.HasDispatchedReinforcement())
				continue;

			if (nowSec - candidate.GetLastReactionTime() < REACTION_COOLDOWN_SEC)
				continue;

			float dSq = vector.DistanceSqXZ(candidate.GetCenter(), contactPos);
			if (dSq < bestDistSq)
			{
				bestDistSq = dSq;
				closestNeighbor = candidate;
			}
		}

		if (closestNeighbor && closestNeighbor.RedirectPatrolToContact(contactPos))
		{
			closestNeighbor.MarkReinforcementDispatched(nowSec);
			if (closestNeighbor.GetLocation())
				Print(string.Format("[COE_WDG] Entraide ambiante : patrouille détachée depuis %1 vers le contact.", closestNeighbor.GetLocation().m_sName), LogLevel.NORMAL);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindMissionAOContact(COE_AO ao, out vector contactPos)
	{
		array<AIGroup> groups = ao.GetAllGroups();
		if (!groups)
			return false;

		foreach (AIGroup group : groups)
		{
			if (!group)
				continue;

			SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(group.FindComponent(SCR_AIGroupUtilityComponent));
			if (!utility || !utility.m_Perception || !utility.m_Perception.m_aTargets || utility.m_Perception.m_aTargets.IsEmpty())
				continue;

			if (utility.m_Perception.m_aTargetEntities && !utility.m_Perception.m_aTargetEntities.IsEmpty() && utility.m_Perception.m_aTargetEntities[0])
			{
				contactPos = utility.m_Perception.m_aTargetEntities[0].GetOrigin();
				return true;
			}

			contactPos = ao.GetOrigin();
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void CollectPlayerPositions(out notnull array<vector> outPositions)
	{
		PlayerManager pm = GetGame().GetPlayerManager();
		if (!pm)
			return;

		array<int> playerIds = {};
		pm.GetPlayers(playerIds);

		foreach (int pid : playerIds)
		{
			IEntity ent = pm.GetPlayerControlledEntity(pid);
			if (!ent)
				continue;

			outPositions.Insert(ent.GetOrigin());
		}
	}

	//------------------------------------------------------------------------------------------------
	protected float GetMinPlayerDistanceSq(vector pos, notnull array<vector> playerPositions)
	{
		float bestSq = float.INFINITY;
		foreach (vector pPos : playerPositions)
		{
			float dSq = vector.DistanceSqXZ(pos, pPos);
			if (dSq < bestSq)
				bestSq = dSq;
		}
		return bestSq;
	}

	//------------------------------------------------------------------------------------------------
	protected COE_WDG_AmbientZone FindClosestEligibleZone(notnull array<vector> playerPositions, float maxDistSq)
	{
		COE_WDG_AmbientZone best;
		float bestSq = maxDistSq;

		foreach (COE_WDG_AmbientZone zone : m_aZones)
		{
			if (!zone || zone.IsActive() || zone.IsCleared() || zone.IsLockedByMission())
				continue;

			float dSq = GetMinPlayerDistanceSq(zone.GetCenter(), playerPositions);
			if (dSq < bestSq)
			{
				bestSq = dSq;
				best = zone;
			}
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected COE_WDG_AmbientZone FindFarthestActiveZone(notnull array<vector> playerPositions)
	{
		COE_WDG_AmbientZone farthest;
		float maxSq = -1.0;

		foreach (COE_WDG_AmbientZone zone : m_aZones)
		{
			if (!zone || !zone.IsActive())
				continue;

			float dSq = GetMinPlayerDistanceSq(zone.GetCenter(), playerPositions);
			if (dSq > maxSq)
			{
				maxSq = dSq;
				farthest = zone;
			}
		}

		return farthest;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsLocationUsedByActiveMission(COE_GameMode gameMode, KSC_Location loc)
	{
		if (!gameMode || !loc)
			return false;

		if (gameMode.COE_GetState() == COE_EGameModeState.INTERMISSION)
			return false;

		array<ref COE_AOParams> nextParams = gameMode.GetNextAOParams();
		if (!nextParams)
			return false;

		foreach (COE_AOParams params : nextParams)
		{
			if (params && params.GetLocation() == loc)
				return true;
		}
		return false;
	}
}
