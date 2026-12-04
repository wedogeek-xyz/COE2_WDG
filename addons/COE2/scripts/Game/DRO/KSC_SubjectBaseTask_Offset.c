//------------------------------------------------------------------------------------------------
// Extension DRO de KSC_SubjectBaseTask :
// - Gère l'état répliqué de la zone de recherche (rayon, confirmation visuelle, nb d'intel)
// - Calcule les recentrages décalés anti-metagaming autour de la cible réelle
// - Gère la fuite des cibles mobiles (HVT/véhicules) et la confirmation visuelle par ligne de vue
// - Empêche KSC_SubjectBaseTask::EOnFrame() de recoller le marqueur sur la cible avant confirmation
//------------------------------------------------------------------------------------------------
modded class KSC_SubjectBaseTask
{
	protected static const float DRO_OFFSET_MIN_RATIO = 0.25;
	protected static const float DRO_OFFSET_MAX_RATIO = 0.75;
	protected static const float DRO_FLEE_CHECK_INTERVAL = 2.0;
	protected static const float DRO_VISUAL_CHECK_INTERVAL = 1.0;

	[RplProp()]
	protected float m_fDRO_SearchRadius = 0;

	[RplProp()]
	protected bool m_bDRO_TargetConfirmed = false;

	[RplProp()]
	protected int m_iDRO_IntelCount = 0;

	protected vector m_vMarkerOffset = vector.Zero;
	protected bool m_bHasMarkerOffset = false;
	protected float m_fDRO_InitialRadius = 300.0;
	protected float m_fDRO_FleeCheckTimer = 0;
	protected float m_fDRO_VisualCheckTimer = 0;
	protected bool m_bDRO_IsMobileTarget = false;

	//------------------------------------------------------------------------------------------------
	float DRO_GetSearchRadius()
	{
		return m_fDRO_SearchRadius;
	}

	//------------------------------------------------------------------------------------------------
	bool DRO_IsTargetConfirmed()
	{
		return m_bDRO_TargetConfirmed;
	}

	//------------------------------------------------------------------------------------------------
	int DRO_GetIntelCount()
	{
		return m_iDRO_IntelCount;
	}

	//------------------------------------------------------------------------------------------------
	//! Initialise la zone de recherche large côté serveur avec un centre décalé de la cible.
	void DRO_InitSearchZone(float initialRadius)
	{
		if (!Replication.IsServer() || initialRadius <= 0)
			return;

		m_fDRO_InitialRadius = initialRadius;
		m_fDRO_SearchRadius = initialRadius;
		m_bDRO_TargetConfirmed = false;
		m_iDRO_IntelCount = 0;
		m_bHasMarkerOffset = true;
		m_fPositionUpdateTimer = 0;

		if (m_pSubject)
			m_bDRO_IsMobileTarget = (ChimeraCharacter.Cast(m_pSubject) != null || Vehicle.Cast(m_pSubject) != null);

		vector truePos = GetSubjectWorldPosition();
		vector newCenter = DRO_ComputeOffsetAroundTarget(truePos, initialRadius);
		m_vMarkerOffset = newCenter - truePos;
		m_vMarkerOffset[1] = 0;

		Replication.BumpMe();
		DRO_MoveTaskMarker(newCenter);
	}

	//------------------------------------------------------------------------------------------------
	//! Réduit la zone de recherche suite à une intel trouvée (recentrage décalé autour de la vraie cible).
	bool DRO_ApplyIntelReduction(float reductionFactor, float minRadius, bool pinpointAtMin)
	{
		if (!Replication.IsServer() || m_bDRO_TargetConfirmed)
			return false;

		float oldRadius = m_fDRO_SearchRadius;
		if (oldRadius <= 0)
			return false;

		float clampedFactor = Math.Clamp(reductionFactor, 0.05, 0.90);
		float newRadius = oldRadius * (1.0 - clampedFactor);

		if (newRadius <= minRadius)
		{
			if (pinpointAtMin)
			{
				DRO_ConfirmTarget(true);
				return true;
			}

			newRadius = minRadius;
		}

		vector truePos = GetSubjectWorldPosition();
		vector oldCenter = GetOrigin();
		vector newCenter = DRO_ComputeOffsetAroundTarget(truePos, newRadius, oldCenter, oldRadius);

		m_vMarkerOffset = newCenter - truePos;
		m_vMarkerOffset[1] = 0;
		m_fDRO_SearchRadius = newRadius;
		m_iDRO_IntelCount++;
		m_bHasMarkerOffset = true;
		m_fPositionUpdateTimer = 0;

		Replication.BumpMe();
		DRO_MoveTaskMarker(newCenter);

		COE_GameMode gameMode = COE_GameMode.GetInstance();
		if (gameMode)
		{
			int roundedRadius = Math.Round(newRadius);
			gameMode.DRO_BroadcastFactionNotification(string.Format("Intel gathered: search area narrowed (~%1 m)", roundedRadius));
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Confirme la position exacte de la cible et supprime le cercle d'incertitude.
	void DRO_ConfirmTarget(bool notify = true)
	{
		if (!Replication.IsServer() || m_bDRO_TargetConfirmed)
			return;

		m_bDRO_TargetConfirmed = true;
		m_fDRO_SearchRadius = 0;
		m_vMarkerOffset = vector.Zero;
		m_bHasMarkerOffset = true;
		m_fPositionUpdateTimer = 0;

		Replication.BumpMe();
		DRO_MoveTaskMarker(GetSubjectWorldPosition());

		if (notify)
		{
			COE_GameMode gameMode = COE_GameMode.GetInstance();
			if (gameMode)
				gameMode.DRO_BroadcastFactionNotification("Target visually confirmed!");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Compatibilité directe avec le mode décalage simple.
	void SetMarkerOffset(vector offset)
	{
		m_vMarkerOffset = offset;
		m_bHasMarkerOffset = true;
		m_fPositionUpdateTimer = 0;
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnFrame(IEntity owner, float timeSlice)
	{
		if (!Replication.IsServer() || !m_bHasMarkerOffset)
		{
			super.EOnFrame(owner, timeSlice);
			return;
		}

		// Neutralise le repositionnement automatique sur m_pSubject.GetOrigin() dans super.EOnFrame()
		m_fPositionUpdateTimer = 0;
		super.EOnFrame(owner, timeSlice);

		SCR_ETaskState state = GetTaskState();
		if (state == SCR_ETaskState.COMPLETED || state == SCR_ETaskState.FAILED || state == SCR_ETaskState.CANCELLED)
			return;

		if (!m_pSubject)
			return;

		if (m_bDRO_TargetConfirmed)
		{
			// Si la cible confirmée est mobile, on actualise sa position exacte périodiquement
			if (m_bDRO_IsMobileTarget)
			{
				m_fDRO_FleeCheckTimer += timeSlice;
				if (m_fDRO_FleeCheckTimer >= DRO_FLEE_CHECK_INTERVAL)
				{
					m_fDRO_FleeCheckTimer = 0;
					vector exactPos = m_pSubject.GetOrigin();
					if (vector.DistanceSqXZ(exactPos, GetOrigin()) > 4.0)
						DRO_MoveTaskMarker(exactPos);
				}
			}
			return;
		}

		if (m_bDRO_IsMobileTarget)
			DRO_CheckMobileTargetEscape(timeSlice);

		DRO_CheckVisualConfirmation(timeSlice);
	}

	//------------------------------------------------------------------------------------------------
	//! Réagit si un HVT ou véhicule sort du périmètre de recherche actuel avant confirmation.
	protected void DRO_CheckMobileTargetEscape(float timeSlice)
	{
		m_fDRO_FleeCheckTimer += timeSlice;
		if (m_fDRO_FleeCheckTimer < DRO_FLEE_CHECK_INTERVAL)
			return;

		m_fDRO_FleeCheckTimer = 0;

		if (m_fDRO_SearchRadius <= 0 || !DRO_IsSubjectAlive())
			return;

		vector subjectPos = m_pSubject.GetOrigin();
		float distFromCenter = vector.DistanceXZ(subjectPos, GetOrigin());
		if (distFromCenter <= m_fDRO_SearchRadius * 0.90)
			return;

		float expandFactor = 1.5;
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (cfg)
			expandFactor = cfg.m_fDRO_FleeExpandFactor;

		float newRadius = Math.Min(m_fDRO_InitialRadius, m_fDRO_SearchRadius * expandFactor);
		vector newCenter = DRO_ComputeOffsetAroundTarget(subjectPos, newRadius);

		m_vMarkerOffset = newCenter - subjectPos;
		m_vMarkerOffset[1] = 0;
		m_fDRO_SearchRadius = newRadius;

		Replication.BumpMe();
		DRO_MoveTaskMarker(newCenter);

		COE_GameMode gameMode = COE_GameMode.GetInstance();
		if (gameMode)
			gameMode.DRO_BroadcastFactionNotification("Target is fleeing! Search perimeter adjusted.");
	}

	//------------------------------------------------------------------------------------------------
	//! Vérifie si un joueur vivant voit directement l'objectif à courte portée.
	protected void DRO_CheckVisualConfirmation(float timeSlice)
	{
		m_fDRO_VisualCheckTimer += timeSlice;
		if (m_fDRO_VisualCheckTimer < DRO_VISUAL_CHECK_INTERVAL)
			return;

		m_fDRO_VisualCheckTimer = 0;

		float confirmDist = 50.0;
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (cfg)
		{
			if (Vehicle.Cast(m_pSubject))
				confirmDist = cfg.m_fDRO_VisualConfirmVehicleDistance;
			else
				confirmDist = cfg.m_fDRO_VisualConfirmDistance;
		}
		else if (Vehicle.Cast(m_pSubject))
		{
			confirmDist = 90.0;
		}

		float confirmDistSq = confirmDist * confirmDist;
		vector subjectPos = m_pSubject.GetOrigin();

		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (!playerMgr)
			return;

		array<int> playerIds = {};
		playerMgr.GetPlayers(playerIds);

		foreach (int playerId : playerIds)
		{
			IEntity playerEnt = playerMgr.GetPlayerControlledEntity(playerId);
			if (!playerEnt)
				continue;

			SCR_ChimeraCharacter playerChar = SCR_ChimeraCharacter.Cast(playerEnt);
			if (playerChar)
			{
				CharacterControllerComponent ctrl = playerChar.GetCharacterController();
				if (ctrl && ctrl.GetLifeState() == ECharacterLifeState.DEAD)
					continue;
			}

			if (vector.DistanceSqXZ(playerEnt.GetOrigin(), subjectPos) > confirmDistSq)
				continue;

			if (DRO_HasLineOfSightToSubject(playerEnt, m_pSubject))
			{
				DRO_ConfirmTarget(true);
				return;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Raycast de ligne de vue entre le joueur et la cible.
	protected bool DRO_HasLineOfSightToSubject(notnull IEntity viewer, notnull IEntity subject)
	{
		BaseWorld world = GetWorld();
		if (!world)
			return false;

		vector mins, maxs;
		subject.GetWorldBounds(mins, maxs);
		vector targetPos = Vector((mins[0] + maxs[0]) * 0.5, (mins[1] + maxs[1]) * 0.5, (mins[2] + maxs[2]) * 0.5);

		TraceParam param = new TraceParam();
		param.Start = viewer.GetOrigin() + Vector(0, 1.55, 0);
		param.End = targetPos;
		param.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		param.Exclude = viewer;
		param.LayerMask = -1;

		float hitFraction = world.TraceMove(param, null);
		if (hitFraction >= 0.99)
			return true;

		if (param.TraceEnt == subject)
			return true;

		if (param.TraceEnt && param.TraceEnt.GetRootParent() == subject.GetRootParent())
			return true;

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Calcule un centre de cercle décalé (25% à 75% du rayon) autour de la vraie cible.
	//! Préfère un nouveau cercle contenu dans le précédent pour éviter le metagaming par intersection.
	protected vector DRO_ComputeOffsetAroundTarget(vector targetPos, float newRadius, vector previousCenter = vector.Zero, float previousRadius = 0)
	{
		float minOffset = newRadius * DRO_OFFSET_MIN_RATIO;
		float maxOffset = newRadius * DRO_OFFSET_MAX_RATIO;

		bool checkContainment = (previousRadius > newRadius && previousCenter != vector.Zero);
		float maxCenterShift = previousRadius - newRadius;
		vector fallbackPos = targetPos;

		for (int i = 0; i < 12; i++)
		{
			float angle = Math.RandomFloat(0, Math.PI2);
			float distance = Math.RandomFloat(minOffset, maxOffset);

			vector candidate = targetPos;
			candidate[0] = candidate[0] + Math.Cos(angle) * distance;
			candidate[2] = candidate[2] + Math.Sin(angle) * distance;

			if (i == 0)
				fallbackPos = candidate;

			if (!checkContainment || vector.DistanceXZ(candidate, previousCenter) <= maxCenterShift)
				return candidate;
		}

		return fallbackPos;
	}

	//------------------------------------------------------------------------------------------------
	protected vector GetSubjectWorldPosition()
	{
		if (m_pSubject)
			return m_pSubject.GetOrigin();

		return GetOrigin();
	}

	//------------------------------------------------------------------------------------------------
	protected bool DRO_IsSubjectAlive()
	{
		if (!m_pSubject)
			return false;

		SCR_ChimeraCharacter char = SCR_ChimeraCharacter.Cast(m_pSubject);
		if (char)
		{
			CharacterControllerComponent ctrl = char.GetCharacterController();
			return (ctrl && ctrl.GetLifeState() != ECharacterLifeState.DEAD);
		}

		SCR_DamageManagerComponent dmg = SCR_DamageManagerComponent.Cast(m_pSubject.FindComponent(SCR_DamageManagerComponent));
		if (dmg)
			return dmg.GetState() != EDamageState.DESTROYED;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void DRO_MoveTaskMarker(vector worldPos)
	{
		if (s_pTaskSystem)
			s_pTaskSystem.MoveTask(this, worldPos);
		else
			SetOrigin(worldPos);
	}
}
