//------------------------------------------------------------------------------------------------
//! Attributs d'éditeur COE2_WDG pour configurer le système DRO dans "Scenario properties".
//! Chaque attribut lit/écrit dans COE_WDG_Config.GetInstance() et déclenche la sauvegarde JSON + réplication.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class COE_DRO_InitialSearchRadiusEditorAttribute : SCR_BaseValueListEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!COE_GameMode.Cast(item))
			return null;

		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!cfg)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(cfg.m_fDRO_InitialSearchRadius);
	}

	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		COE_GameMode gameMode = COE_GameMode.Cast(item);
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!gameMode || !cfg || !var)
			return;

		float radius = Math.Round(var.GetFloat());
		cfg.m_fDRO_InitialSearchRadius = radius;
		gameMode.SetAORadius(radius);
		gameMode.WDG_ScheduleSaveAndSyncConfig();
	}

	override void UpdateInterlinkedVariables(SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, bool isInit = false)
	{
		if (!var)
			return;

		SCR_BaseEditorAttributeVar varMin;
		manager.GetAttributeVariable(COE_DRO_MinSearchRadiusEditorAttribute, varMin);
		if (!varMin || varMin.GetFloat() <= var.GetFloat())
			return;

		manager.SetAttributeVariable(COE_DRO_MinSearchRadiusEditorAttribute, SCR_BaseEditorAttributeVar.CreateFloat(var.GetFloat()));
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class COE_DRO_MinSearchRadiusEditorAttribute : SCR_BaseValueListEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!COE_GameMode.Cast(item))
			return null;

		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!cfg)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(cfg.m_fDRO_MinSearchRadius);
	}

	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		COE_GameMode gameMode = COE_GameMode.Cast(item);
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!gameMode || !cfg || !var)
			return;

		cfg.m_fDRO_MinSearchRadius = Math.Round(var.GetFloat());
		gameMode.WDG_ScheduleSaveAndSyncConfig();
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class COE_DRO_RadiusReductionFactorEditorAttribute : SCR_BaseValueListEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!COE_GameMode.Cast(item))
			return null;

		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!cfg)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(Math.Round(cfg.m_fDRO_RadiusReductionFactor * 100.0));
	}

	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		COE_GameMode gameMode = COE_GameMode.Cast(item);
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!gameMode || !cfg || !var)
			return;

		cfg.m_fDRO_RadiusReductionFactor = Math.Clamp(Math.Round(var.GetFloat()) / 100.0, 0.10, 0.75);
		gameMode.WDG_ScheduleSaveAndSyncConfig();
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class COE_DRO_PhysicalIntelBonusReductionEditorAttribute : SCR_BaseValueListEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!COE_GameMode.Cast(item))
			return null;

		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!cfg)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(Math.Round(cfg.m_fDRO_PhysicalIntelBonusReduction * 100.0));
	}

	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		COE_GameMode gameMode = COE_GameMode.Cast(item);
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!gameMode || !cfg || !var)
			return;

		cfg.m_fDRO_PhysicalIntelBonusReduction = Math.Clamp(Math.Round(var.GetFloat()) / 100.0, 0.0, 0.40);
		gameMode.WDG_ScheduleSaveAndSyncConfig();
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class COE_DRO_PinpointAtMinRadiusEditorAttribute : SCR_BaseEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!COE_GameMode.Cast(item))
			return null;

		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!cfg)
			return null;

		return SCR_BaseEditorAttributeVar.CreateBool(cfg.m_bDRO_PinpointAtMinRadius);
	}

	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		COE_GameMode gameMode = COE_GameMode.Cast(item);
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!gameMode || !cfg || !var)
			return;

		cfg.m_bDRO_PinpointAtMinRadius = var.GetBool();
		gameMode.WDG_ScheduleSaveAndSyncConfig();
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class COE_DRO_CorpseIntelChanceEditorAttribute : SCR_BaseValueListEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!COE_GameMode.Cast(item))
			return null;

		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!cfg)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(Math.Round(cfg.m_fDRO_CorpseIntelChance * 100.0));
	}

	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		COE_GameMode gameMode = COE_GameMode.Cast(item);
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!gameMode || !cfg || !var)
			return;

		cfg.m_fDRO_CorpseIntelChance = Math.Clamp(Math.Round(var.GetFloat()) / 100.0, 0.0, 1.0);
		gameMode.WDG_ScheduleSaveAndSyncConfig();
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class COE_DRO_PhysicalIntelCountMinEditorAttribute : SCR_BaseValueListEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!COE_GameMode.Cast(item))
			return null;

		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!cfg)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(cfg.m_iDRO_PhysicalIntelCountMin);
	}

	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		COE_GameMode gameMode = COE_GameMode.Cast(item);
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!gameMode || !cfg || !var)
			return;

		cfg.m_iDRO_PhysicalIntelCountMin = Math.Round(var.GetFloat());
		gameMode.WDG_ScheduleSaveAndSyncConfig();
	}

	override void UpdateInterlinkedVariables(SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, bool isInit = false)
	{
		if (!var)
			return;

		SCR_BaseEditorAttributeVar varMax;
		manager.GetAttributeVariable(COE_DRO_PhysicalIntelCountMaxEditorAttribute, varMax);
		if (!varMax || varMax.GetFloat() >= var.GetFloat())
			return;

		manager.SetAttributeVariable(COE_DRO_PhysicalIntelCountMaxEditorAttribute, SCR_BaseEditorAttributeVar.CreateFloat(var.GetFloat()));
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class COE_DRO_PhysicalIntelCountMaxEditorAttribute : SCR_BaseValueListEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!COE_GameMode.Cast(item))
			return null;

		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!cfg)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(cfg.m_iDRO_PhysicalIntelCountMax);
	}

	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		COE_GameMode gameMode = COE_GameMode.Cast(item);
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!gameMode || !cfg || !var)
			return;

		cfg.m_iDRO_PhysicalIntelCountMax = Math.Round(var.GetFloat());
		gameMode.WDG_ScheduleSaveAndSyncConfig();
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class COE_DRO_VisualConfirmDistanceEditorAttribute : SCR_BaseValueListEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!COE_GameMode.Cast(item))
			return null;

		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!cfg)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(cfg.m_fDRO_VisualConfirmDistance);
	}

	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		COE_GameMode gameMode = COE_GameMode.Cast(item);
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!gameMode || !cfg || !var)
			return;

		cfg.m_fDRO_VisualConfirmDistance = Math.Round(var.GetFloat());
		gameMode.WDG_ScheduleSaveAndSyncConfig();
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class COE_DRO_VisualConfirmVehicleDistanceEditorAttribute : SCR_BaseValueListEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!COE_GameMode.Cast(item))
			return null;

		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!cfg)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(cfg.m_fDRO_VisualConfirmVehicleDistance);
	}

	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		COE_GameMode gameMode = COE_GameMode.Cast(item);
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!gameMode || !cfg || !var)
			return;

		cfg.m_fDRO_VisualConfirmVehicleDistance = Math.Round(var.GetFloat());
		gameMode.WDG_ScheduleSaveAndSyncConfig();
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class COE_DRO_FleeExpandFactorEditorAttribute : SCR_BaseValueListEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!COE_GameMode.Cast(item))
			return null;

		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!cfg)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(cfg.m_fDRO_FleeExpandFactor);
	}

	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		COE_GameMode gameMode = COE_GameMode.Cast(item);
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!gameMode || !cfg || !var)
			return;

		cfg.m_fDRO_FleeExpandFactor = var.GetFloat();
		gameMode.WDG_ScheduleSaveAndSyncConfig();
	}
}
