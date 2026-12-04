//------------------------------------------------------------------------------------------------
class COE_DRO_IntelObjectComponentClass : ScriptComponentClass
{
}

//------------------------------------------------------------------------------------------------
// Composant placé sur les objets physiques d'intel (dossiers, cartes, ordinateurs portables).
// Gère la consommation répliquée côté serveur et la réduction de zone de recherche.
//------------------------------------------------------------------------------------------------
class COE_DRO_IntelObjectComponent : ScriptComponent
{
	[RplProp()]
	protected bool m_bConsumed = false;

	protected COE_AO m_pOwnerAO;
	protected InventoryItemComponent m_pItemComponent;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (!GetGame().InPlayMode() || !Replication.IsServer())
			return;

		// Filet de sécurité : si l'objet possède un InventoryItemComponent actif et est ramassé
		// dans l'inventaire d'un joueur, on déclenche également l'intel.
		m_pItemComponent = InventoryItemComponent.Cast(owner.FindComponent(InventoryItemComponent));
		if (m_pItemComponent)
			m_pItemComponent.m_OnParentSlotChangedInvoker.Insert(OnParentSlotChanged);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (m_pItemComponent)
			m_pItemComponent.m_OnParentSlotChangedInvoker.Remove(OnParentSlotChanged);

		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	void SetOwnerAO(COE_AO ao)
	{
		if (!Replication.IsServer())
			return;

		m_pOwnerAO = ao;
	}

	//------------------------------------------------------------------------------------------------
	bool IsConsumed()
	{
		return m_bConsumed;
	}

	//------------------------------------------------------------------------------------------------
	bool TryConsumeIntel(IEntity collector)
	{
		if (!Replication.IsServer() || m_bConsumed)
			return false;

		m_bConsumed = true;
		Replication.BumpMe();

		IEntity owner = GetOwner();
		float bonusReduction = 0.15;
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (cfg)
			bonusReduction = cfg.m_fDRO_PhysicalIntelBonusReduction;

		if (m_pOwnerAO && owner)
			m_pOwnerAO.DRO_OnIntelCollected(owner.GetOrigin(), bonusReduction, collector);

		if (owner)
			GetGame().GetCallqueue().CallLater(DeleteConsumedIntelEntity, 250, false, owner);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnParentSlotChanged(InventoryStorageSlot oldSlot, InventoryStorageSlot newSlot)
	{
		if (!Replication.IsServer() || !newSlot || m_bConsumed)
			return;

		IEntity collector;
		if (newSlot.GetOwner())
			collector = newSlot.GetOwner().GetRootParent();

		TryConsumeIntel(collector);
	}

	//------------------------------------------------------------------------------------------------
	protected void DeleteConsumedIntelEntity(IEntity entity)
	{
		if (entity)
			SCR_EntityHelper.DeleteEntityAndChildren(entity);
	}
}
