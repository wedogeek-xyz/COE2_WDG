//------------------------------------------------------------------------------------------------
//! Configuration centralisée WDG (WeDoGeek) pour COE2_WDG :
//! - Classe de données pure instanciée par COE_GameMode (réplication & RPC portés par COE_GameMode)
//! - Persistance JSON dans $profile:COE2_WDG_Config.json via JsonSaveContext / JsonLoadContext
//------------------------------------------------------------------------------------------------
class COE_WDG_Config
{
	protected static const string CONFIG_FILE_PATH = "$profile:COE2_WDG_Config.json";
	protected static ref COE_WDG_Config s_pFallbackInstance;

	// --- Section 1 : Zones de recherche & Intel (DRO) ---
	float m_fDRO_InitialSearchRadius = 300.0;
	float m_fDRO_MinSearchRadius = 40.0;
	float m_fDRO_RadiusReductionFactor = 0.40;
	float m_fDRO_PhysicalIntelBonusReduction = 0.15;
	bool m_bDRO_PinpointAtMinRadius = false;
	float m_fDRO_CorpseIntelChance = 0.20;
	int m_iDRO_PhysicalIntelCountMin = 2;
	int m_iDRO_PhysicalIntelCountMax = 4;
	float m_fDRO_VisualConfirmDistance = 50.0;
	float m_fDRO_VisualConfirmVehicleDistance = 90.0;
	float m_fDRO_FleeExpandFactor = 1.5;

	// --- Section 2 : Peuplement ambiant (AO sans objectif) ---
	bool m_bAmbientPopEnabled = true;
	int m_iAmbientMaxZones = 4;
	float m_fAmbientActivationRadius = 1000.0;

	// --- Section 3 : Renforts mobiles réactifs (QRF) ---
	bool m_bQRFEnabled = true;
	float m_fQRFTriggerDelay = 120.0;
	float m_fQRFCooldown = 300.0;
	int m_iQRFMaxWavesPerAO = 2;

	// --- Section 4 : Missions Convoi (AO A -> AO B) ---
	bool m_bConvoyEnabled = true;
	float m_fConvoySpawnWeight = 0.35;
	float m_fConvoyStuckTimeout = 45.0;

	// --- Section 5 : Brouillage radio (Camions de commandement) ---
	bool m_bJammerEnabled = true;
	float m_fJammerRadius = 500.0;

	//------------------------------------------------------------------------------------------------
	//! Accesseur statique fiable : retourne l'instance portée par COE_GameMode,
	//! ou une instance de repli si COE_GameMode n'est pas encore disponible.
	static COE_WDG_Config GetInstance()
	{
		COE_GameMode gameMode = COE_GameMode.GetInstance();
		if (gameMode)
		{
			COE_WDG_Config cfg = gameMode.GetWDGConfig();
			if (cfg)
				return cfg;
		}

		if (!s_pFallbackInstance)
		{
			s_pFallbackInstance = new COE_WDG_Config();
			if (Replication.IsServer())
				s_pFallbackInstance.LoadFromFile();
		}

		return s_pFallbackInstance;
	}

	//------------------------------------------------------------------------------------------------
	void ResetToDefaults()
	{
		m_fDRO_InitialSearchRadius = 300.0;
		m_fDRO_MinSearchRadius = 40.0;
		m_fDRO_RadiusReductionFactor = 0.40;
		m_fDRO_PhysicalIntelBonusReduction = 0.15;
		m_bDRO_PinpointAtMinRadius = false;
		m_fDRO_CorpseIntelChance = 0.20;
		m_iDRO_PhysicalIntelCountMin = 2;
		m_iDRO_PhysicalIntelCountMax = 4;
		m_fDRO_VisualConfirmDistance = 50.0;
		m_fDRO_VisualConfirmVehicleDistance = 90.0;
		m_fDRO_FleeExpandFactor = 1.5;

		m_bAmbientPopEnabled = true;
		m_iAmbientMaxZones = 4;
		m_fAmbientActivationRadius = 1000.0;

		m_bQRFEnabled = true;
		m_fQRFTriggerDelay = 120.0;
		m_fQRFCooldown = 300.0;
		m_iQRFMaxWavesPerAO = 2;

		m_bConvoyEnabled = true;
		m_fConvoySpawnWeight = 0.35;
		m_fConvoyStuckTimeout = 45.0;

		m_bJammerEnabled = true;
		m_fJammerRadius = 500.0;
	}

	//------------------------------------------------------------------------------------------------
	void ClampValues()
	{
		m_fDRO_InitialSearchRadius = Math.Clamp(m_fDRO_InitialSearchRadius, 100.0, 1000.0);
		m_fDRO_MinSearchRadius = Math.Clamp(m_fDRO_MinSearchRadius, 10.0, 150.0);
		if (m_fDRO_MinSearchRadius > m_fDRO_InitialSearchRadius)
			m_fDRO_MinSearchRadius = m_fDRO_InitialSearchRadius;
		m_fDRO_RadiusReductionFactor = Math.Clamp(m_fDRO_RadiusReductionFactor, 0.10, 0.75);
		m_fDRO_PhysicalIntelBonusReduction = Math.Clamp(m_fDRO_PhysicalIntelBonusReduction, 0.0, 0.40);
		m_fDRO_CorpseIntelChance = Math.Clamp(m_fDRO_CorpseIntelChance, 0.0, 1.0);
		m_iDRO_PhysicalIntelCountMin = Math.ClampInt(m_iDRO_PhysicalIntelCountMin, 0, 10);
		m_iDRO_PhysicalIntelCountMax = Math.ClampInt(m_iDRO_PhysicalIntelCountMax, m_iDRO_PhysicalIntelCountMin, 15);
		m_fDRO_VisualConfirmDistance = Math.Clamp(m_fDRO_VisualConfirmDistance, 10.0, 150.0);
		m_fDRO_VisualConfirmVehicleDistance = Math.Clamp(m_fDRO_VisualConfirmVehicleDistance, 20.0, 250.0);
		m_fDRO_FleeExpandFactor = Math.Clamp(m_fDRO_FleeExpandFactor, 1.0, 2.5);

		m_iAmbientMaxZones = Math.ClampInt(m_iAmbientMaxZones, 0, 15);
		m_fAmbientActivationRadius = Math.Clamp(m_fAmbientActivationRadius, 400.0, 2000.0);

		m_fQRFTriggerDelay = Math.Clamp(m_fQRFTriggerDelay, 30.0, 300.0);
		m_fQRFCooldown = Math.Clamp(m_fQRFCooldown, 60.0, 900.0);
		m_iQRFMaxWavesPerAO = Math.ClampInt(m_iQRFMaxWavesPerAO, 0, 5);

		m_fConvoySpawnWeight = Math.Clamp(m_fConvoySpawnWeight, 0.0, 1.0);
		m_fConvoyStuckTimeout = Math.Clamp(m_fConvoyStuckTimeout, 15.0, 120.0);

		m_fJammerRadius = Math.Clamp(m_fJammerRadius, 100.0, 1500.0);
	}

	//------------------------------------------------------------------------------------------------
	string SerializeToJson()
	{
		JsonSaveContext ctx = new JsonSaveContext();
		WriteToContext(ctx);
		return ctx.SaveToString();
	}

	//------------------------------------------------------------------------------------------------
	bool DeserializeFromJson(string json)
	{
		if (json.IsEmpty())
			return false;

		ResetToDefaults();
		JsonLoadContext ctx = new JsonLoadContext();
		if (!ctx.LoadFromString(json))
			return false;

		ReadFromContext(ctx);
		ClampValues();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool SaveToFile()
	{
		if (!Replication.IsServer())
			return false;

		ClampValues();
		JsonSaveContext ctx = new JsonSaveContext();
		WriteToContext(ctx);
		return ctx.SaveToFile(CONFIG_FILE_PATH);
	}

	//------------------------------------------------------------------------------------------------
	bool LoadFromFile()
	{
		if (!Replication.IsServer())
			return false;

		ResetToDefaults();
		JsonLoadContext ctx = new JsonLoadContext();
		if (!ctx.LoadFromFile(CONFIG_FILE_PATH))
			return false;

		ReadFromContext(ctx);
		ClampValues();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Demande côté client/hôte d'appliquer et sauvegarder une nouvelle configuration JSON sur le serveur.
	void RequestApplyConfig(string configJson)
	{
		COE_GameMode gameMode = COE_GameMode.GetInstance();
		if (gameMode)
		{
			gameMode.WDG_RequestApplyConfig(configJson);
			return;
		}

		if (Replication.IsServer())
			ApplyConfigServer(configJson);
	}

	//------------------------------------------------------------------------------------------------
	void ApplyConfigServer(string configJson)
	{
		if (!Replication.IsServer())
			return;

		if (!DeserializeFromJson(configJson))
			return;

		SaveToFile();

		COE_GameMode gameMode = COE_GameMode.GetInstance();
		if (gameMode)
			gameMode.WDG_SyncConfigFromInstance();
	}

	//------------------------------------------------------------------------------------------------
	protected void WriteToContext(JsonSaveContext ctx)
	{
		ctx.WriteValue("m_fDRO_InitialSearchRadius", m_fDRO_InitialSearchRadius);
		ctx.WriteValue("m_fDRO_MinSearchRadius", m_fDRO_MinSearchRadius);
		ctx.WriteValue("m_fDRO_RadiusReductionFactor", m_fDRO_RadiusReductionFactor);
		ctx.WriteValue("m_fDRO_PhysicalIntelBonusReduction", m_fDRO_PhysicalIntelBonusReduction);
		ctx.WriteValue("m_bDRO_PinpointAtMinRadius", m_bDRO_PinpointAtMinRadius);
		ctx.WriteValue("m_fDRO_CorpseIntelChance", m_fDRO_CorpseIntelChance);
		ctx.WriteValue("m_iDRO_PhysicalIntelCountMin", m_iDRO_PhysicalIntelCountMin);
		ctx.WriteValue("m_iDRO_PhysicalIntelCountMax", m_iDRO_PhysicalIntelCountMax);
		ctx.WriteValue("m_fDRO_VisualConfirmDistance", m_fDRO_VisualConfirmDistance);
		ctx.WriteValue("m_fDRO_VisualConfirmVehicleDistance", m_fDRO_VisualConfirmVehicleDistance);
		ctx.WriteValue("m_fDRO_FleeExpandFactor", m_fDRO_FleeExpandFactor);

		ctx.WriteValue("m_bAmbientPopEnabled", m_bAmbientPopEnabled);
		ctx.WriteValue("m_iAmbientMaxZones", m_iAmbientMaxZones);
		ctx.WriteValue("m_fAmbientActivationRadius", m_fAmbientActivationRadius);

		ctx.WriteValue("m_bQRFEnabled", m_bQRFEnabled);
		ctx.WriteValue("m_fQRFTriggerDelay", m_fQRFTriggerDelay);
		ctx.WriteValue("m_fQRFCooldown", m_fQRFCooldown);
		ctx.WriteValue("m_iQRFMaxWavesPerAO", m_iQRFMaxWavesPerAO);

		ctx.WriteValue("m_bConvoyEnabled", m_bConvoyEnabled);
		ctx.WriteValue("m_fConvoySpawnWeight", m_fConvoySpawnWeight);
		ctx.WriteValue("m_fConvoyStuckTimeout", m_fConvoyStuckTimeout);

		ctx.WriteValue("m_bJammerEnabled", m_bJammerEnabled);
		ctx.WriteValue("m_fJammerRadius", m_fJammerRadius);
	}

	//------------------------------------------------------------------------------------------------
	protected void ReadFromContext(JsonLoadContext ctx)
	{
		ctx.ReadValue("m_fDRO_InitialSearchRadius", m_fDRO_InitialSearchRadius);
		ctx.ReadValue("m_fDRO_MinSearchRadius", m_fDRO_MinSearchRadius);
		ctx.ReadValue("m_fDRO_RadiusReductionFactor", m_fDRO_RadiusReductionFactor);
		ctx.ReadValue("m_fDRO_PhysicalIntelBonusReduction", m_fDRO_PhysicalIntelBonusReduction);
		ctx.ReadValue("m_bDRO_PinpointAtMinRadius", m_bDRO_PinpointAtMinRadius);
		ctx.ReadValue("m_fDRO_CorpseIntelChance", m_fDRO_CorpseIntelChance);
		ctx.ReadValue("m_iDRO_PhysicalIntelCountMin", m_iDRO_PhysicalIntelCountMin);
		ctx.ReadValue("m_iDRO_PhysicalIntelCountMax", m_iDRO_PhysicalIntelCountMax);
		ctx.ReadValue("m_fDRO_VisualConfirmDistance", m_fDRO_VisualConfirmDistance);
		ctx.ReadValue("m_fDRO_VisualConfirmVehicleDistance", m_fDRO_VisualConfirmVehicleDistance);
		ctx.ReadValue("m_fDRO_FleeExpandFactor", m_fDRO_FleeExpandFactor);

		ctx.ReadValue("m_bAmbientPopEnabled", m_bAmbientPopEnabled);
		ctx.ReadValue("m_iAmbientMaxZones", m_iAmbientMaxZones);
		ctx.ReadValue("m_fAmbientActivationRadius", m_fAmbientActivationRadius);

		ctx.ReadValue("m_bQRFEnabled", m_bQRFEnabled);
		ctx.ReadValue("m_fQRFTriggerDelay", m_fQRFTriggerDelay);
		ctx.ReadValue("m_fQRFCooldown", m_fQRFCooldown);
		ctx.ReadValue("m_iQRFMaxWavesPerAO", m_iQRFMaxWavesPerAO);

		ctx.ReadValue("m_bConvoyEnabled", m_bConvoyEnabled);
		ctx.ReadValue("m_fConvoySpawnWeight", m_fConvoySpawnWeight);
		ctx.ReadValue("m_fConvoyStuckTimeout", m_fConvoyStuckTimeout);

		ctx.ReadValue("m_bJammerEnabled", m_bJammerEnabled);
		ctx.ReadValue("m_fJammerRadius", m_fJammerRadius);
	}
}
