//------------------------------------------------------------------------------------------------
//! Attributs d'éditeur COE2_WDG pour le peuplement ambiant dans "Scenario properties".
//! Chaque attribut lit/écrit dans COE_WDG_Config.GetInstance() et sauvegarde/réplique à chaud.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class COE_WDG_AmbientPopEnabledEditorAttribute : SCR_BaseEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!COE_GameMode.Cast(item))
			return null;

		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!cfg)
			return null;

		return SCR_BaseEditorAttributeVar.CreateBool(cfg.m_bAmbientPopEnabled);
	}

	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		COE_GameMode gameMode = COE_GameMode.Cast(item);
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!gameMode || !cfg || !var)
			return;

		cfg.m_bAmbientPopEnabled = var.GetBool();
		gameMode.WDG_ScheduleSaveAndSyncConfig();
	}

	override void UpdateInterlinkedVariables(SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, bool isInit = false)
	{
		if (isInit)
		{
			manager.SetAttributeAsSubAttribute(COE_WDG_AmbientMaxZonesEditorAttribute);
			manager.SetAttributeAsSubAttribute(COE_WDG_AmbientActivationRadiusEditorAttribute);
		}

		if (!var)
			return;

		bool enabled = var.GetBool();
		manager.SetAttributeEnabled(COE_WDG_AmbientMaxZonesEditorAttribute, enabled);
		manager.SetAttributeEnabled(COE_WDG_AmbientActivationRadiusEditorAttribute, enabled);
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class COE_WDG_AmbientMaxZonesEditorAttribute : SCR_BaseValueListEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!COE_GameMode.Cast(item))
			return null;

		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!cfg)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(cfg.m_iAmbientMaxZones);
	}

	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		COE_GameMode gameMode = COE_GameMode.Cast(item);
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!gameMode || !cfg || !var)
			return;

		cfg.m_iAmbientMaxZones = Math.ClampInt(Math.Round(var.GetFloat()), 0, 15);
		gameMode.WDG_ScheduleSaveAndSyncConfig();
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class COE_WDG_AmbientActivationRadiusEditorAttribute : SCR_BaseValueListEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!COE_GameMode.Cast(item))
			return null;

		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!cfg)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(cfg.m_fAmbientActivationRadius);
	}

	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		COE_GameMode gameMode = COE_GameMode.Cast(item);
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!gameMode || !cfg || !var)
			return;

		cfg.m_fAmbientActivationRadius = Math.Clamp(Math.Round(var.GetFloat()), 400.0, 2000.0);
		gameMode.WDG_ScheduleSaveAndSyncConfig();
	}
}
