//------------------------------------------------------------------------------------------------
//! Action du tableau de commandement au QG pour ouvrir le menu "Réglages WDG".
//------------------------------------------------------------------------------------------------
class COE_WDGSettingsUserAction : COE_BaseCommanderBoardUserAction
{
	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		COE_WDGSettingsMenu.Open();
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		COE_GameMode gameMode = COE_GameMode.GetInstance();
		if (!gameMode)
			return false;

		return gameMode.IsCommander(SCR_PlayerController.GetLocalPlayerId());
	}
}
