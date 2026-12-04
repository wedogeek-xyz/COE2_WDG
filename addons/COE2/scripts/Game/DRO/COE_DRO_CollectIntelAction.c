//------------------------------------------------------------------------------------------------
// Action contextuelle sur les objets de renseignement physiques (dossiers, cartes, ordinateurs).
//------------------------------------------------------------------------------------------------
class COE_DRO_CollectIntelAction : ScriptedUserAction
{
	[Attribute(defvalue: "Gather intel", desc: "Libellé affiché sur l'action contextuelle")]
	protected LocalizedString m_sActionText;

	//------------------------------------------------------------------------------------------------
	override bool HasLocalEffectOnlyScript()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		if (!user)
			return false;

		IEntity owner = GetOwner();
		if (!owner)
			return false;

		COE_DRO_IntelObjectComponent intelComp = COE_DRO_IntelObjectComponent.Cast(owner.FindComponent(COE_DRO_IntelObjectComponent));
		if (!intelComp || intelComp.IsConsumed())
			return false;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		return CanBeShownScript(user);
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!Replication.IsServer() || !pOwnerEntity)
			return;

		COE_DRO_IntelObjectComponent intelComp = COE_DRO_IntelObjectComponent.Cast(pOwnerEntity.FindComponent(COE_DRO_IntelObjectComponent));
		if (!intelComp)
			return;

		intelComp.TryConsumeIntel(pUserEntity);
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		outName = m_sActionText;
		return true;
	}
}
