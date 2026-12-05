//------------------------------------------------------------------------------------------------
enum COE_EWDGWildernessStyle
{
	LIGHT_CAMP = 0,     // Clairière / lisière : tentes, bivouac léger, 1-2 fortifications légères
	FOB_FORTIFIED = 1   // Champ dégagé : avant-poste fortifié, bunkers, tentes, tourelles, véhicules
}

//------------------------------------------------------------------------------------------------
//! Métadonnées répliquées d'un emplacement de camp en pleine nature (hors villes).
//------------------------------------------------------------------------------------------------
class COE_WDG_WildernessSpotData
{
	string m_sName;
	vector m_vCenter;
	float m_fRadius;
	int m_iStyle; // COE_EWDGWildernessStyle
}

//------------------------------------------------------------------------------------------------
//! Analyse KSC_WorldSlotsConfig côté serveur pour détecter des zones plates hors villes
//! propices à la création d'avant-postes fortifiés (FOB) ou de camps légers (bivouacs).
//! Les emplacements sont sérialisés en JSON pour réplication exacte aux clients / JIP
//! afin de conserver l'alignement d'index utilisé par COE_AOParams.
//------------------------------------------------------------------------------------------------
class COE_WDG_WildernessLocationGenerator
{
	protected static const int MAX_WILDERNESS_SPOTS = 8;
	protected static const float MIN_DIST_FROM_EXISTING_TOWN = 280.0;
	protected static const float MIN_DIST_FROM_MAIN_BASE = 450.0;
	protected static const float MIN_DIST_BETWEEN_SPOTS = 450.0;
	protected static const float SPOT_CLUSTER_RADIUS = 140.0;
	protected static const float SPOT_AREA_RADIUS = 150.0;
	protected static const int MIN_FLAT_SLOTS_FOR_CAMP = 3;
	protected static const int MIN_LARGE_OR_MED_FOR_FOB = 2;
	protected static const int MIN_TOTAL_SLOTS_FOR_FOB = 6;
	protected static const int MAX_CANDIDATE_SAMPLES = 600;
	protected static const int MAX_STORED_SLOTS_PER_BUCKET = 2500;

	//------------------------------------------------------------------------------------------------
	//! Génère côté serveur une liste d'emplacements de camps hors villes à partir des slots plats KSC.
	static void GenerateServerSpots(COE_GameMode gameMode, array<ref KSC_Location> baseLocations, notnull array<ref COE_WDG_WildernessSpotData> outSpots)
	{
		outSpots.Clear();

		if (!Replication.IsServer() || !gameMode)
			return;

		KSC_WorldSlotsConfig slotsCfg = gameMode.KSC_GetWorldSlotsConfig();
		if (!slotsCfg || !slotsCfg.m_mTerrainSlots)
			return;

		// Collecte les slots plats de la carte par catégorie
		array<vector> largeMedSlots = {};
		array<vector> smallSlots = {};

		foreach (KSC_TerrainSlotConfig entry : slotsCfg.m_mTerrainSlots)
		{
			if (!entry || !entry.m_mMatrix)
				continue;

			bool isLargeMed = (entry.m_eLabel == EEditableEntityLabel.SLOT_FLAT_LARGE || entry.m_eLabel == EEditableEntityLabel.SLOT_FLAT_MEDIUM);
			bool isSmall = (entry.m_eLabel == EEditableEntityLabel.SLOT_FLAT_SMALL);
			if (!isLargeMed && !isSmall)
				continue;

			array<int> rows = entry.m_mMatrix.GetRowIcs();
			array<int> cols = entry.m_mMatrix.GetColIcs();
			if (!rows || !cols)
				continue;

			int count = rows.Count();
			if (count <= 0)
				continue;

			// Sous-échantillonne régulièrement pour éviter les tableaux > 32767 éléments et accélérer le scan
			int step = 1;
			if (count > MAX_STORED_SLOTS_PER_BUCKET)
				step = Math.Max(1, count / MAX_STORED_SLOTS_PER_BUCKET);

			for (int i = 0; i < count; i += step)
			{
				vector pos = Vector(rows[i], 0, cols[i]);
				if (isLargeMed)
					largeMedSlots.Insert(pos);
				else
					smallSlots.Insert(pos);
			}
		}

		if (largeMedSlots.IsEmpty() && smallSlots.IsEmpty())
			return;

		// Liste combinée pour le comptage de densité autour d'un candidat
		array<vector> allFlatSlots = {};
		allFlatSlots.Reserve(largeMedSlots.Count() + smallSlots.Count());
		allFlatSlots.InsertAll(largeMedSlots);
		allFlatSlots.InsertAll(smallSlots);

		vector mainBasePos = gameMode.GetMainBasePos();
		float minTownSq = MIN_DIST_FROM_EXISTING_TOWN * MIN_DIST_FROM_EXISTING_TOWN;
		float minBaseSq = MIN_DIST_FROM_MAIN_BASE * MIN_DIST_FROM_MAIN_BASE;
		float minSpotSq = MIN_DIST_BETWEEN_SPOTS * MIN_DIST_BETWEEN_SPOTS;
		float clusterSq = SPOT_CLUSTER_RADIUS * SPOT_CLUSTER_RADIUS;

		array<string> callsigns = {
			"Alpha", "Bravo", "Charlie", "Delta", "Echo", "Foxtrot",
			"Golf", "Hotel", "India", "Juliet", "Kilo", "Lima"
		};

		int attempts = Math.Min(MAX_CANDIDATE_SAMPLES, allFlatSlots.Count());
		int fobCount = 0;
		int campCount = 0;

		for (int attempt = 0; attempt < attempts && outSpots.Count() < MAX_WILDERNESS_SPOTS; attempt++)
		{
			// Privilégie légèrement les slots large/medium au début pour obtenir un bon mix FOB + Camps légers
			vector candidate;
			if (!largeMedSlots.IsEmpty() && (attempt % 2 == 0 || smallSlots.IsEmpty()))
				candidate = GetSafeRandomElement(largeMedSlots);
			else
				candidate = GetSafeRandomElement(smallSlots);

			if (KSC_TerrainHelper.SurfaceIsWater(candidate))
				continue;

			if (mainBasePos != vector.Zero && vector.DistanceSqXZ(candidate, mainBasePos) < minBaseSq)
				continue;

			if (IsTooCloseToExistingLocations(candidate, baseLocations, minTownSq))
				continue;

			if (IsTooCloseToSpots(candidate, outSpots, minSpotSq))
				continue;

			// Évalue la densité de slots plats dans le rayon du camp
			int nearbyLargeMed = CountSlotsWithinSq(candidate, largeMedSlots, clusterSq);
			int nearbySmall = CountSlotsWithinSq(candidate, smallSlots, clusterSq);
			int totalNearby = nearbyLargeMed + nearbySmall;

			if (totalNearby < MIN_FLAT_SLOTS_FOR_CAMP)
				continue;

			// Détermine le style selon le terrain (champ dégagé -> FOB fortifié, clairière/lisière -> Camp léger)
			COE_EWDGWildernessStyle style = COE_EWDGWildernessStyle.LIGHT_CAMP;
			if (nearbyLargeMed >= MIN_LARGE_OR_MED_FOR_FOB || totalNearby >= MIN_TOTAL_SLOTS_FOR_FOB)
			{
				// Garde un mix équilibré si on a déjà beaucoup de FOBs
				if (fobCount <= campCount + 1)
					style = COE_EWDGWildernessStyle.FOB_FORTIFIED;
			}

			int callsignIdx = outSpots.Count();
			string callsign;
			if (callsignIdx < callsigns.Count())
				callsign = callsigns[callsignIdx];
			else
				callsign = string.Format("%1", callsignIdx + 1);

			COE_WDG_WildernessSpotData spot = new COE_WDG_WildernessSpotData();
			spot.m_vCenter = Vector(candidate[0], SCR_TerrainHelper.GetTerrainY(candidate), candidate[2]);
			spot.m_fRadius = SPOT_AREA_RADIUS;
			spot.m_iStyle = style;

			if (style == COE_EWDGWildernessStyle.FOB_FORTIFIED)
			{
				spot.m_sName = string.Format("FOB %1", callsign);
				fobCount++;
			}
			else
			{
				spot.m_sName = string.Format("Camp %1", callsign);
				campCount++;
			}

			outSpots.Insert(spot);
			Print(string.Format("[COE_WDG] Spot hors ville : %1 @ <%2, %3>", spot.m_sName, Math.Round(spot.m_vCenter[0]), Math.Round(spot.m_vCenter[2])), LogLevel.NORMAL);
		}

		Print(string.Format("[COE_WDG] Emplacements hors villes générés : %1 (%2 FOB, %3 Camps légers).", outSpots.Count(), fobCount, campCount), LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	protected static vector GetSafeRandomElement(notnull array<vector> arr)
	{
		int count = arr.Count();
		if (count <= 0)
			return vector.Zero;

		int idx = Math.Floor(Math.RandomFloat(0, count));
		if (idx < 0)
			idx = 0;
		else if (idx >= count)
			idx = count - 1;

		return arr[idx];
	}

	//------------------------------------------------------------------------------------------------
	static KSC_Location CreateLocationFromSpot(notnull COE_WDG_WildernessSpotData spot)
	{
		KSC_Location loc = new KSC_Location();
		loc.m_sName = spot.m_sName;
		loc.m_vCenter = spot.m_vCenter;

		array<float> polygon = {};
		const int segments = 16;
		polygon.Reserve(segments * 2);
		for (int i = 0; i < segments; i++)
		{
			float angle = (Math.PI2 * i) / segments;
			polygon.Insert(spot.m_vCenter[0] + Math.Cos(angle) * spot.m_fRadius);
			polygon.Insert(spot.m_vCenter[2] + Math.Sin(angle) * spot.m_fRadius);
		}

		loc.m_Area = new KSC_PolygonArea(polygon);
		return loc;
	}

	//------------------------------------------------------------------------------------------------
	static string SerializeSpotsToJson(array<ref COE_WDG_WildernessSpotData> spots)
	{
		if (!spots || spots.IsEmpty())
			return string.Empty;

		JsonSaveContext ctx = new JsonSaveContext();
		ctx.WriteValue("count", spots.Count());

		for (int i = 0; i < spots.Count(); i++)
		{
			COE_WDG_WildernessSpotData s = spots[i];
			if (!s)
				continue;

			ctx.WriteValue(string.Format("n_%1", i), s.m_sName);
			ctx.WriteValue(string.Format("x_%1", i), s.m_vCenter[0]);
			ctx.WriteValue(string.Format("y_%1", i), s.m_vCenter[1]);
			ctx.WriteValue(string.Format("z_%1", i), s.m_vCenter[2]);
			ctx.WriteValue(string.Format("r_%1", i), s.m_fRadius);
			ctx.WriteValue(string.Format("s_%1", i), s.m_iStyle);
		}

		return ctx.SaveToString();
	}

	//------------------------------------------------------------------------------------------------
	static bool DeserializeSpotsFromJson(string json, notnull array<ref COE_WDG_WildernessSpotData> outSpots)
	{
		outSpots.Clear();
		if (json.IsEmpty())
			return false;

		JsonLoadContext ctx = new JsonLoadContext();
		if (!ctx.LoadFromString(json))
			return false;

		int count = 0;
		ctx.ReadValue("count", count);
		if (count <= 0)
			return false;

		for (int i = 0; i < count; i++)
		{
			COE_WDG_WildernessSpotData s = new COE_WDG_WildernessSpotData();
			float x, y, z;
			ctx.ReadValue(string.Format("n_%1", i), s.m_sName);
			ctx.ReadValue(string.Format("x_%1", i), x);
			ctx.ReadValue(string.Format("y_%1", i), y);
			ctx.ReadValue(string.Format("z_%1", i), z);
			ctx.ReadValue(string.Format("r_%1", i), s.m_fRadius);
			ctx.ReadValue(string.Format("s_%1", i), s.m_iStyle);
			s.m_vCenter = Vector(x, y, z);
			outSpots.Insert(s);
		}

		return !outSpots.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsTooCloseToExistingLocations(vector pos, array<ref KSC_Location> locations, float minDistSq)
	{
		if (!locations)
			return false;

		foreach (KSC_Location loc : locations)
		{
			if (!loc)
				continue;

			if (vector.DistanceSqXZ(pos, loc.m_vCenter) < minDistSq)
				return true;

			if (loc.m_Area && loc.m_Area.IsPointInArea(pos))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsTooCloseToSpots(vector pos, array<ref COE_WDG_WildernessSpotData> spots, float minDistSq)
	{
		foreach (COE_WDG_WildernessSpotData spot : spots)
		{
			if (!spot)
				continue;

			if (vector.DistanceSqXZ(pos, spot.m_vCenter) < minDistSq)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static int CountSlotsWithinSq(vector center, array<vector> slots, float radiusSq)
	{
		int count = 0;
		foreach (vector slot : slots)
		{
			if (vector.DistanceSqXZ(center, slot) <= radiusSq)
				count++;
		}
		return count;
	}
}
