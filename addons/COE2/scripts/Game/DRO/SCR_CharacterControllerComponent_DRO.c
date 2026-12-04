//------------------------------------------------------------------------------------------------
// Stocke côté serveur si un ennemi porte un renseignement DRO et réplique uniquement s'il a déjà été fouillé.
//------------------------------------------------------------------------------------------------
modded class SCR_CharacterControllerComponent
{
	[RplProp()]
	protected bool m_bDRO_CorpseSearched = false;

	protected bool m_bDRO_HasIntel = false;
	protected COE_AO m_pDRO_OwnerAO;

	//------------------------------------------------------------------------------------------------
	//! Attribue côté serveur l'AO propriétaire et la présence éventuelle d'intel sur cette IA.
	void DRO_SetIntelData(COE_AO ao, bool hasIntel)
	{
		if (!Replication.IsServer())
			return;

		m_pDRO_OwnerAO = ao;
		m_bDRO_HasIntel = hasIntel;
	}

	//------------------------------------------------------------------------------------------------
	bool DRO_IsCorpseSearched()
	{
		return m_bDRO_CorpseSearched;
	}

	//------------------------------------------------------------------------------------------------
	bool DRO_HasRegisteredAO()
	{
		return m_pDRO_OwnerAO != null;
	}

	//------------------------------------------------------------------------------------------------
	//! Exécuté côté serveur lorsqu'un joueur fouille ce corps.
	bool DRO_TrySearchCorpse(IEntity searcher)
	{
		if (!Replication.IsServer())
			return false;

		if (m_bDRO_CorpseSearched)
			return false;

		if (GetLifeState() == ECharacterLifeState.ALIVE)
			return false;

		m_bDRO_CorpseSearched = true;
		Replication.BumpMe();

		if (m_bDRO_HasIntel && m_pDRO_OwnerAO)
		{
			m_bDRO_HasIntel = false;
			if (m_pDRO_OwnerAO.DRO_OnIntelCollected(GetOwner().GetOrigin(), 0.0, searcher))
				return true;
		}

		COE_GameMode gameMode = COE_GameMode.GetInstance();
		if (gameMode && searcher)
			gameMode.DRO_NotifyPlayerEntity(searcher, "No useful intel found on this body.");

		return false;
	}
}
