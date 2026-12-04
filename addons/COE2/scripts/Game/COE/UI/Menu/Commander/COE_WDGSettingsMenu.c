//------------------------------------------------------------------------------------------------
class COE_WDGSliderHandler : ScriptedWidgetEventHandler
{
	protected COE_WDGSettingsMenu m_pMenu;
	protected COE_WDGSettingRowData m_pRow;

	//------------------------------------------------------------------------------------------------
	void Init(COE_WDGSettingsMenu menu, COE_WDGSettingRowData row)
	{
		m_pMenu = menu;
		m_pRow = row;
	}

	//------------------------------------------------------------------------------------------------
	override bool OnChange(Widget w, bool finished)
	{
		SliderWidget slider = SliderWidget.Cast(w);
		if (m_pMenu && m_pRow && slider)
		{
			m_pMenu.OnWDGSettingChanged(m_pRow, slider.GetCurrent());
			return true;
		}
		return false;
	}
}

//------------------------------------------------------------------------------------------------
class COE_WDGSettingRowData
{
	string m_sKey;
	bool m_bIsBool;
	bool m_bIsInt;
	float m_fMin;
	float m_fMax;
	float m_fStep;
	string m_sUnit;
	CheckBoxWidget m_wCheckBox;
	SliderWidget m_wSlider;
	TextWidget m_wValueText;
}

//------------------------------------------------------------------------------------------------
//! Panneau UI "Réglages WDG" pour le Commandant au QG.
//! Construit dynamiquement les 5 sections de paramètres sur WorkspaceWidget sans nécessiter
//! d'entrée ChimeraMenus.conf ni de GUID dans un .layout.
//------------------------------------------------------------------------------------------------
class COE_WDGSettingsMenu : ScriptedWidgetEventHandler
{
	protected static ref COE_WDGSettingsMenu s_pInstance;

	protected Widget m_wBackdrop;
	protected VerticalLayoutWidget m_wListContainer;
	protected ButtonWidget m_wApplyButton;
	protected ButtonWidget m_wDefaultsButton;
	protected ButtonWidget m_wCloseButton;

	protected ref array<ref COE_WDGSettingRowData> m_aRows = {};
	protected ref array<ref COE_WDGSliderHandler> m_aSliderHandlers = {};

	//------------------------------------------------------------------------------------------------
	static void Open()
	{
		if (s_pInstance)
			return;

		s_pInstance = new COE_WDGSettingsMenu();
		s_pInstance.Show();
	}

	//------------------------------------------------------------------------------------------------
	void Show()
	{
		SCR_HUDManagerComponent hud = GetGame().GetHUDManager();
		if (hud)
			hud.SetVisible(false);

		InputManager inputMgr = GetGame().GetInputManager();
		if (inputMgr)
		{
			inputMgr.ActivateContext("MenuContext");
			inputMgr.AddActionListener("MenuBack", EActionTrigger.DOWN, OnBackAction);
		}

		GetGame().GetCallqueue().CallLater(ActivateInputContextTick, 0, true);

		BuildDynamicUI();
		PopulateAllSections();

		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (cfg)
			RefreshWidgetsFromConfig(cfg);
	}

	//------------------------------------------------------------------------------------------------
	void Close()
	{
		if (GetGame())
		{
			GetGame().GetCallqueue().Remove(ActivateInputContextTick);

			InputManager inputMgr = GetGame().GetInputManager();
			if (inputMgr)
				inputMgr.RemoveActionListener("MenuBack", EActionTrigger.DOWN, OnBackAction);

			SCR_HUDManagerComponent hud = GetGame().GetHUDManager();
			if (hud)
				hud.SetVisible(true);
		}

		m_aSliderHandlers.Clear();
		m_aRows.Clear();

		if (m_wBackdrop)
		{
			m_wBackdrop.RemoveHandler(this);
			m_wBackdrop.RemoveFromHierarchy();
			m_wBackdrop = null;
		}

		s_pInstance = null;
	}

	//------------------------------------------------------------------------------------------------
	protected void ActivateInputContextTick()
	{
		InputManager inputMgr = GetGame().GetInputManager();
		if (inputMgr)
			inputMgr.ActivateContext("MenuContext");
	}

	//------------------------------------------------------------------------------------------------
	protected void OnBackAction()
	{
		Close();
	}

	//------------------------------------------------------------------------------------------------
	override bool OnClick(Widget w, int x, int y, int button)
	{
		if (w == m_wApplyButton)
		{
			OnApplyClicked();
			return true;
		}

		if (w == m_wDefaultsButton)
		{
			OnDefaultsClicked();
			return true;
		}

		if (w == m_wCloseButton)
		{
			Close();
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	void OnWDGSettingChanged(COE_WDGSettingRowData row, float value)
	{
		UpdateSliderValueText(row, value);
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildDynamicUI()
	{
		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!ws)
			return;

		// Fond semi-transparent plein écran directement sur WorkspaceWidget
		PanelWidget backdrop = PanelWidget.Cast(ws.CreateWidget(WidgetType.PanelWidgetTypeID, WidgetFlags.VISIBLE, Color.FromRGBA(10, 12, 16, 200), 100, ws));
		m_wBackdrop = backdrop;
		m_wBackdrop.AddHandler(this);
		FrameSlot.SetAnchorMin(backdrop, 0, 0);
		FrameSlot.SetAnchorMax(backdrop, 1, 1);
		FrameSlot.SetOffsets(backdrop, 0, 0, 0, 0);

		// Fenêtre centrale
		PanelWidget window = PanelWidget.Cast(ws.CreateWidget(WidgetType.PanelWidgetTypeID, WidgetFlags.VISIBLE, Color.FromRGBA(24, 28, 34, 245), 11, backdrop));
		FrameSlot.SetAnchorMin(window, 0.5, 0.5);
		FrameSlot.SetAnchorMax(window, 0.5, 0.5);
		FrameSlot.SetAlignment(window, 0.5, 0.5);
		FrameSlot.SetSize(window, 900, 760);

		VerticalLayoutWidget mainLayout = VerticalLayoutWidget.Cast(ws.CreateWidget(WidgetType.VerticalLayoutWidgetTypeID, WidgetFlags.VISIBLE, Color.White, 12, window));
		FrameSlot.SetAnchorMin(mainLayout, 0, 0);
		FrameSlot.SetAnchorMax(mainLayout, 1, 1);
		FrameSlot.SetOffsets(mainLayout, 20, 16, -20, -16);

		// Titre
		TextWidget title = TextWidget.Cast(ws.CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE, Color.FromRGBA(235, 195, 95, 255), 13, mainLayout));
		title.SetText("Réglages WDG (WeDoGeek)");
		title.SetExactFontSize(26);

		// Zone scrollable
		ScrollLayoutWidget scroll = ScrollLayoutWidget.Cast(ws.CreateWidget(WidgetType.ScrollLayoutWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.CLIPCHILDREN, Color.White, 13, mainLayout));
		m_wListContainer = VerticalLayoutWidget.Cast(ws.CreateWidget(WidgetType.VerticalLayoutWidgetTypeID, WidgetFlags.VISIBLE, Color.White, 14, scroll));

		// Barre de boutons en bas
		HorizontalLayoutWidget footer = HorizontalLayoutWidget.Cast(ws.CreateWidget(WidgetType.HorizontalLayoutWidgetTypeID, WidgetFlags.VISIBLE, Color.White, 13, mainLayout));

		m_wApplyButton = CreateActionButton(ws, footer, "Appliquer & Sauvegarder", Color.FromRGBA(45, 115, 65, 255));
		m_wDefaultsButton = CreateActionButton(ws, footer, "Valeurs par défaut", Color.FromRGBA(95, 95, 105, 255));
		m_wCloseButton = CreateActionButton(ws, footer, "Fermer", Color.FromRGBA(130, 50, 50, 255));
	}

	//------------------------------------------------------------------------------------------------
	protected ButtonWidget CreateActionButton(WorkspaceWidget ws, Widget parent, string label, Color bgColor)
	{
		ButtonWidget btn = ButtonWidget.Cast(ws.CreateWidget(WidgetType.ButtonWidgetTypeID, WidgetFlags.VISIBLE, bgColor, 15, parent));
		TextWidget txt = TextWidget.Cast(ws.CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE, Color.White, 16, btn));
		txt.SetText(label);
		txt.SetExactFontSize(18);
		FrameSlot.SetAnchorMin(txt, 0, 0);
		FrameSlot.SetAnchorMax(txt, 1, 1);
		FrameSlot.SetOffsets(txt, 8, 4, -8, -4);
		return btn;
	}

	//------------------------------------------------------------------------------------------------
	protected void PopulateAllSections()
	{
		m_aRows.Clear();

		AddSectionHeader("1. Zones de recherche & Intel (DRO)");
		AddNumericRow("m_fDRO_InitialSearchRadius", "Taille de l'AO / Rayon initial", 100, 1000, 10, false, "m");
		AddNumericRow("m_fDRO_MinSearchRadius", "Rayon minimal de recherche", 10, 150, 5, false, "m");
		AddNumericRow("m_fDRO_RadiusReductionFactor", "Réduction par intel (corps)", 10, 75, 5, true, "%");
		AddNumericRow("m_fDRO_PhysicalIntelBonusReduction", "Bonus réduction intel physique", 0, 40, 5, true, "%");
		AddBoolRow("m_bDRO_PinpointAtMinRadius", "Révéler cible au rayon minimal");
		AddNumericRow("m_fDRO_CorpseIntelChance", "Probabilité d'intel sur corps", 0, 100, 5, true, "%");
		AddNumericRow("m_iDRO_PhysicalIntelCountMin", "Intel physiques min / AO", 0, 10, 1, true, "");
		AddNumericRow("m_iDRO_PhysicalIntelCountMax", "Intel physiques max / AO", 0, 15, 1, true, "");
		AddNumericRow("m_fDRO_VisualConfirmDistance", "Confirmation visuelle (humains/objets)", 10, 150, 5, false, "m");
		AddNumericRow("m_fDRO_VisualConfirmVehicleDistance", "Confirmation visuelle (véhicules)", 20, 250, 5, false, "m");
		AddNumericRow("m_fDRO_FleeExpandFactor", "Facteur élargissement si fuite", 1.0, 2.5, 0.1, false, "x");
	}

	//------------------------------------------------------------------------------------------------
	protected void AddSectionHeader(string title)
	{
		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!ws || !m_wListContainer)
			return;

		TextWidget header = TextWidget.Cast(ws.CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE, Color.FromRGBA(220, 180, 80, 255), 15, m_wListContainer));
		header.SetText(title);
		header.SetExactFontSize(19);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddBoolRow(string key, string label)
	{
		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!ws || !m_wListContainer)
			return;

		HorizontalLayoutWidget rowWidget = HorizontalLayoutWidget.Cast(ws.CreateWidget(WidgetType.HorizontalLayoutWidgetTypeID, WidgetFlags.VISIBLE, Color.White, 15, m_wListContainer));

		TextWidget lbl = TextWidget.Cast(ws.CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE, Color.White, 16, rowWidget));
		lbl.SetText(label);
		lbl.SetExactFontSize(15);

		CheckBoxWidget cb = CheckBoxWidget.Cast(ws.CreateWidget(WidgetType.CheckBoxWidgetTypeID, WidgetFlags.VISIBLE, Color.White, 16, rowWidget));

		COE_WDGSettingRowData data = new COE_WDGSettingRowData();
		data.m_sKey = key;
		data.m_bIsBool = true;
		data.m_wCheckBox = cb;
		m_aRows.Insert(data);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddNumericRow(string key, string label, float minVal, float maxVal, float step, bool isInt, string unit)
	{
		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!ws || !m_wListContainer)
			return;

		HorizontalLayoutWidget rowWidget = HorizontalLayoutWidget.Cast(ws.CreateWidget(WidgetType.HorizontalLayoutWidgetTypeID, WidgetFlags.VISIBLE, Color.White, 15, m_wListContainer));

		TextWidget lbl = TextWidget.Cast(ws.CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE, Color.White, 16, rowWidget));
		lbl.SetText(label);
		lbl.SetExactFontSize(15);

		SliderWidget slider = SliderWidget.Cast(ws.CreateWidget(WidgetType.SliderWidgetTypeID, WidgetFlags.VISIBLE, Color.White, 16, rowWidget));
		slider.SetMin(minVal);
		slider.SetMax(maxVal);
		slider.SetStep(step);

		TextWidget valText = TextWidget.Cast(ws.CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE, Color.FromRGBA(180, 220, 255, 255), 16, rowWidget));
		valText.SetExactFontSize(15);

		COE_WDGSettingRowData data = new COE_WDGSettingRowData();
		data.m_sKey = key;
		data.m_bIsBool = false;
		data.m_bIsInt = isInt;
		data.m_fMin = minVal;
		data.m_fMax = maxVal;
		data.m_fStep = step;
		data.m_sUnit = unit;
		data.m_wSlider = slider;
		data.m_wValueText = valText;
		m_aRows.Insert(data);

		COE_WDGSliderHandler handler = new COE_WDGSliderHandler();
		handler.Init(this, data);
		slider.AddHandler(handler);
		m_aSliderHandlers.Insert(handler);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateSliderValueText(COE_WDGSettingRowData row, float value)
	{
		if (!row || !row.m_wValueText)
			return;

		string formatted;
		if (row.m_bIsInt)
			formatted = string.Format("%1", Math.Round(value));
		else
			formatted = string.Format("%1", Math.Round(value * 100.0) / 100.0);

		if (!row.m_sUnit.IsEmpty())
			formatted = string.Format("%1 %2", formatted, row.m_sUnit);

		row.m_wValueText.SetText(formatted);
	}

	//------------------------------------------------------------------------------------------------
	protected void RefreshWidgetsFromConfig(COE_WDG_Config cfg)
	{
		if (!cfg)
			return;

		foreach (COE_WDGSettingRowData row : m_aRows)
		{
			if (row.m_bIsBool && row.m_wCheckBox)
			{
				row.m_wCheckBox.SetChecked(GetBoolValue(cfg, row.m_sKey));
			}
			else if (row.m_wSlider)
			{
				float val = GetNumericValue(cfg, row.m_sKey);
				row.m_wSlider.SetCurrent(val);
				UpdateSliderValueText(row, val);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ReadWidgetsToConfig(COE_WDG_Config cfg)
	{
		if (!cfg)
			return;

		foreach (COE_WDGSettingRowData row : m_aRows)
		{
			if (row.m_bIsBool && row.m_wCheckBox)
				SetBoolValue(cfg, row.m_sKey, row.m_wCheckBox.IsChecked());
			else if (row.m_wSlider)
				SetNumericValue(cfg, row.m_sKey, row.m_wSlider.GetCurrent());
		}

		cfg.ClampValues();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnApplyClicked()
	{
		COE_WDG_Config cfg = COE_WDG_Config.GetInstance();
		if (!cfg)
			return;

		ReadWidgetsToConfig(cfg);
		cfg.RequestApplyConfig(cfg.SerializeToJson());

		SCR_PopUpNotification popup = SCR_PopUpNotification.GetInstance();
		if (popup)
			popup.PopupMsg("Réglages WDG appliqués et sauvegardés.", prio: SCR_ECampaignPopupPriority.DEFAULT);

		Close();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnDefaultsClicked()
	{
		foreach (COE_WDGSettingRowData row : m_aRows)
		{
			if (row.m_bIsBool && row.m_wCheckBox)
			{
				row.m_wCheckBox.SetChecked(GetDefaultBoolValue(row.m_sKey));
			}
			else if (row.m_wSlider)
			{
				float val = GetDefaultNumericValue(row.m_sKey);
				row.m_wSlider.SetCurrent(val);
				UpdateSliderValueText(row, val);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool GetDefaultBoolValue(string key)
	{
		switch (key)
		{
			case "m_bDRO_PinpointAtMinRadius": return false;
			case "m_bAmbientPopEnabled": return true;
			case "m_bQRFEnabled": return true;
			case "m_bConvoyEnabled": return true;
			case "m_bJammerEnabled": return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected float GetDefaultNumericValue(string key)
	{
		switch (key)
		{
			case "m_fDRO_InitialSearchRadius": return 300.0;
			case "m_fDRO_MinSearchRadius": return 40.0;
			case "m_fDRO_RadiusReductionFactor": return 40;
			case "m_fDRO_PhysicalIntelBonusReduction": return 15;
			case "m_fDRO_CorpseIntelChance": return 20;
			case "m_iDRO_PhysicalIntelCountMin": return 2;
			case "m_iDRO_PhysicalIntelCountMax": return 4;
			case "m_fDRO_VisualConfirmDistance": return 50.0;
			case "m_fDRO_VisualConfirmVehicleDistance": return 90.0;
			case "m_fDRO_FleeExpandFactor": return 1.5;
			case "m_iAmbientMaxZones": return 4;
			case "m_fAmbientActivationRadius": return 1000.0;
			case "m_fQRFTriggerDelay": return 120.0;
			case "m_fQRFCooldown": return 300.0;
			case "m_iQRFMaxWavesPerAO": return 2;
			case "m_fConvoySpawnWeight": return 0.35;
			case "m_fConvoyStuckTimeout": return 45.0;
			case "m_fJammerRadius": return 500.0;
		}
		return 0.0;
	}

	//------------------------------------------------------------------------------------------------
	protected bool GetBoolValue(COE_WDG_Config cfg, string key)
	{
		switch (key)
		{
			case "m_bDRO_PinpointAtMinRadius": return cfg.m_bDRO_PinpointAtMinRadius;
			case "m_bAmbientPopEnabled": return cfg.m_bAmbientPopEnabled;
			case "m_bQRFEnabled": return cfg.m_bQRFEnabled;
			case "m_bConvoyEnabled": return cfg.m_bConvoyEnabled;
			case "m_bJammerEnabled": return cfg.m_bJammerEnabled;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetBoolValue(COE_WDG_Config cfg, string key, bool val)
	{
		switch (key)
		{
			case "m_bDRO_PinpointAtMinRadius": cfg.m_bDRO_PinpointAtMinRadius = val; break;
			case "m_bAmbientPopEnabled": cfg.m_bAmbientPopEnabled = val; break;
			case "m_bQRFEnabled": cfg.m_bQRFEnabled = val; break;
			case "m_bConvoyEnabled": cfg.m_bConvoyEnabled = val; break;
			case "m_bJammerEnabled": cfg.m_bJammerEnabled = val; break;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected float GetNumericValue(COE_WDG_Config cfg, string key)
	{
		switch (key)
		{
			case "m_fDRO_InitialSearchRadius": return cfg.m_fDRO_InitialSearchRadius;
			case "m_fDRO_MinSearchRadius": return cfg.m_fDRO_MinSearchRadius;
			case "m_fDRO_RadiusReductionFactor": return Math.Round(cfg.m_fDRO_RadiusReductionFactor * 100.0);
			case "m_fDRO_PhysicalIntelBonusReduction": return Math.Round(cfg.m_fDRO_PhysicalIntelBonusReduction * 100.0);
			case "m_fDRO_CorpseIntelChance": return Math.Round(cfg.m_fDRO_CorpseIntelChance * 100.0);
			case "m_iDRO_PhysicalIntelCountMin": return cfg.m_iDRO_PhysicalIntelCountMin;
			case "m_iDRO_PhysicalIntelCountMax": return cfg.m_iDRO_PhysicalIntelCountMax;
			case "m_fDRO_VisualConfirmDistance": return cfg.m_fDRO_VisualConfirmDistance;
			case "m_fDRO_VisualConfirmVehicleDistance": return cfg.m_fDRO_VisualConfirmVehicleDistance;
			case "m_fDRO_FleeExpandFactor": return cfg.m_fDRO_FleeExpandFactor;
			case "m_iAmbientMaxZones": return cfg.m_iAmbientMaxZones;
			case "m_fAmbientActivationRadius": return cfg.m_fAmbientActivationRadius;
			case "m_fQRFTriggerDelay": return cfg.m_fQRFTriggerDelay;
			case "m_fQRFCooldown": return cfg.m_fQRFCooldown;
			case "m_iQRFMaxWavesPerAO": return cfg.m_iQRFMaxWavesPerAO;
			case "m_fConvoySpawnWeight": return cfg.m_fConvoySpawnWeight;
			case "m_fConvoyStuckTimeout": return cfg.m_fConvoyStuckTimeout;
			case "m_fJammerRadius": return cfg.m_fJammerRadius;
		}
		return 0.0;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetNumericValue(COE_WDG_Config cfg, string key, float val)
	{
		switch (key)
		{
			case "m_fDRO_InitialSearchRadius": cfg.m_fDRO_InitialSearchRadius = val; break;
			case "m_fDRO_MinSearchRadius": cfg.m_fDRO_MinSearchRadius = val; break;
			case "m_fDRO_RadiusReductionFactor": cfg.m_fDRO_RadiusReductionFactor = Math.Round(val) * 0.01; break;
			case "m_fDRO_PhysicalIntelBonusReduction": cfg.m_fDRO_PhysicalIntelBonusReduction = Math.Round(val) * 0.01; break;
			case "m_fDRO_CorpseIntelChance": cfg.m_fDRO_CorpseIntelChance = Math.Round(val) * 0.01; break;
			case "m_iDRO_PhysicalIntelCountMin": cfg.m_iDRO_PhysicalIntelCountMin = Math.Round(val); break;
			case "m_iDRO_PhysicalIntelCountMax": cfg.m_iDRO_PhysicalIntelCountMax = Math.Round(val); break;
			case "m_fDRO_VisualConfirmDistance": cfg.m_fDRO_VisualConfirmDistance = val; break;
			case "m_fDRO_VisualConfirmVehicleDistance": cfg.m_fDRO_VisualConfirmVehicleDistance = val; break;
			case "m_fDRO_FleeExpandFactor": cfg.m_fDRO_FleeExpandFactor = val; break;
			case "m_iAmbientMaxZones": cfg.m_iAmbientMaxZones = Math.Round(val); break;
			case "m_fAmbientActivationRadius": cfg.m_fAmbientActivationRadius = val; break;
			case "m_fQRFTriggerDelay": cfg.m_fQRFTriggerDelay = val; break;
			case "m_fQRFCooldown": cfg.m_fQRFCooldown = val; break;
			case "m_iQRFMaxWavesPerAO": cfg.m_iQRFMaxWavesPerAO = Math.Round(val); break;
			case "m_fConvoySpawnWeight": cfg.m_fConvoySpawnWeight = val; break;
			case "m_fConvoyStuckTimeout": cfg.m_fConvoyStuckTimeout = val; break;
			case "m_fJammerRadius": cfg.m_fJammerRadius = val; break;
		}
	}
}
