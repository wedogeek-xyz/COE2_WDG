//------------------------------------------------------------------------------------------------
// Action contextuelle pour fouiller un corps ennemi neutralisé à la recherche de renseignements.
// À attacher dans le Workbench sur l'override de Character_Base.et (ActionsManagerComponent).
//------------------------------------------------------------------------------------------------
class COE_DRO_SearchCorpseAction : ScriptedUserAction
{
	[Attribute(defvalue: "Search body for intel", desc: "Libellé affiché sur l'action contextuelle")]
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

		SCR_ChimeraCharacter ownerChar = SCR_ChimeraCharacter.Cast(GetOwner());
		if (!ownerChar || ownerChar == user)
			return false;

		SCR_CharacterControllerComponent ctrl = SCR_CharacterControllerComponent.Cast(ownerChar.GetCharacterController());
		if (!ctrl)
			return false;

		if (ctrl.GetLifeState() == ECharacterLifeState.ALIVE)
			return false;

		if (ctrl.DRO_IsCorpseSearched())
			return false;

		// Exclure uniquement notre propre faction (évite le spam sur les alliés en coop)
		SCR_ChimeraCharacter userChar = SCR_ChimeraCharacter.Cast(user);
		if (userChar && ownerChar.GetFaction() && userChar.GetFaction() == ownerChar.GetFaction())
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
		if (!Replication.IsServer())
			return;

		SCR_ChimeraCharacter ownerChar = SCR_ChimeraCharacter.Cast(pOwnerEntity);
		if (!ownerChar)
			return;

		SCR_CharacterControllerComponent ctrl = SCR_CharacterControllerComponent.Cast(ownerChar.GetCharacterController());
		if (!ctrl)
			return;

		ctrl.DRO_TrySearchCorpse(pUserEntity);
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		outName = m_sActionText;
		return true;
	}
}
