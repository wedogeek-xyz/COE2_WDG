# Combat Ops Enhanced 2 — WeDoGeek Edition (`COE2_WDG`)

[![License](https://img.shields.io/badge/License-APL--SA-orange.svg?style=flat-square)](https://github.com/Kexanone/COE2_AR/blob/main/LICENSE.md)

**`COE2_WDG`** is a community fork by the **WeDoGeek (WDG)** team of [**Combat Ops Enhanced 2 (COE2)**](https://github.com/Kexanone/COE2_AR), created by **Kex (Kexanone)**.

> 🙏 **Credits & Thanks:** Huge thanks to **Kexanone** for creating *Combat Ops Enhanced 2* and releasing it under APL-SA, as well as to [mbrdmn](https://steamcommunity.com/workshop/filedetails/?id=722652837) for the original *Dynamic Recon Ops* inspiration.

Co-operative infantry gameplay with dynamic objectives for [Arma Reforger](https://reforger.armaplatform.com/).

---

## WDG Additions & Modifications

### 1. Dynamic Recon Ops (DRO) Search Zones & Intel System
- **Uncertain Search Perimeters:** Active objectives (`KSC_SubjectBaseTask`, excluding global `Clear Area` tasks) start inside an offset tactical search circle with diagonal map hatching instead of revealing the exact target marker at mission start.
- **Intel Gathering & Perimeter Narrowing:**
  - **Enemy Corpse Search (`COE_DRO_SearchCorpseAction`):** Players can search neutralized enemies for intel based on a configurable probability (`m_fDRO_CorpseIntelChance`), compatible with **ACE Medical** (supports both `DEAD` and `INCAPACITATED` states, excluding friendly faction).
  - **Physical Intel Folders (`COE_DRO_IntelFolder.et`):** Collectible intel documents (`COE_DRO_CollectIntelAction` + `COE_DRO_IntelObjectComponent`) automatically placed on tables, desks, and building interiors inside the AO, granting an extra radius reduction bonus.
  - **Anti-Metagaming Recentering:** Each piece of intel shrinks a random unconfirmed objective's circle while keeping the target offset inside the new perimeter (with optional immediate pinpoint reveal at minimum radius).
- **Line-of-Sight Visual Confirmation & Mobile Targets:** Approaching within visual range with unobstructed line of sight reveals the exact target marker (separate distances for infantry/objects vs. vehicles/installations). If a mobile HVT or vehicle escapes the current search circle, the perimeter automatically expands.

### 2. Native "WDG - Zones DRO" Tab in Scenario Properties
- Integrated directly into the Commander's **Scenario properties** (`Edit.conf` / `WDG_DRO.conf`) alongside vanilla and Combat Ops tabs.
- **Unified AO Size:** Single setting (*Taille de l'AO / Rayon initial*, `100–1000 m`) driving the *Select AO* map preview, enemy patrols, *Clear Area* task radius, and initial DRO search circles in 1:1 sync.
- **Server-Authoritative Persistence & Replication:** Settings are managed by `COE_WDG_Config`, saved automatically to `$profile:COE2_WDG_Config.json`, and replicated to all clients and JIP players.

### 3. Dynamic Ambient Population & Combat Reactivity (AI Streaming)
- **Proximity-Based Streaming (`COE_WDG_AmbientPopManager`):** Unused locations outside the main base safe radius (`700 m`) and active mission AOs are dynamically populated with light enemy garrisons (defense squad + mobile foot patrol) when players enter the configurable activation radius (`m_fAmbientActivationRadius`, default `1000 m`), and cleanly despawned with a `+300 m` hysteresis buffer.
- **Persistent Casualties & Mission Handoff:** Surviving defenders and patrols are remembered across despawn/respawn cycles until mission reset or faction change; active mission AOs automatically lock and despawn any overlapping ambient zone to prevent duplicates.
- **Checkpoints & Wilderness Bivouacs:** Ambient town zones have a 60% chance to deploy a light roadblock checkpoint, while ambient wilderness spots deploy hidden bivouacs (tent + optional light fortification).
- **Local & Neighbor Reactivity:** Active patrols redirect toward detected contacts, and nearby active ambient zones (`< 700 m`) or active mission AOs can trigger light flanking support from the closest neighboring ambient patrol without pulling every sector on the map.
- **Scenario Properties Controls:** Configured live via the **Scenario properties** editor (`COE_WDG_AmbientEditorAttributes`: toggle, max active zones `0–15`, activation radius `400–2000 m`), persisted in `$profile:COE2_WDG_Config.json`.

### 4. Procedural Wilderness FOBs & Field Camps
- **Wilderness Location Generator (`COE_WDG_WildernessLocationGenerator`):** Analyzes KSC's pre-scanned flat terrain slots (`SLOT_FLAT_LARGE`, `SLOT_FLAT_MEDIUM`, `SLOT_FLAT_SMALL`) server-side to generate up to 8 military sites outside existing towns (`>= 280 m`), main base (`>= 450 m`), and water, spaced `>= 450 m` apart.
- **Terrain-Driven Styles:**
  - **`FOB Alpha` / `FOB Bravo` (`FOB_FORTIFIED`):** Open-field fortified outposts with 2–3 tents, 4–6 manned fortifications/turrets, and off-road armed vehicles.
  - **`Camp Charlie` / `Camp Delta` (`LIGHT_CAMP`):** Forest-edge/clearing bivouacs with 1–2 tents, 1–2 light fortifications, and at most 1 armed vehicle.
- **Seamless Commander Map UX & JIP Sync:** Wilderness spots are replicated via JSON (`OnWildernessLocationsReplicated`) so indices match `COE_AOParams` for JIP clients, and appear directly in *Select AO* with tactical green markers (`COE_MapUILocation`) compatible with the existing radial task menu.
- **Full Objective & DRO Compatibility:** All task builders (`Enemy Officer`, `Free Hostage`, `Destroy Cache`, `Find Intel`, `Destroy Vehicle`, `Destroy Installation`, `Demine`, `Clear Area`) include tent/flat-slot/ground-snap fallbacks so every objective type and physical DRO intel folder works without pre-existing buildings (with civilians disabled in military wilderness camps).

### 5. Stability Fixes
- Deferred exfiltration task creation (`CreateExfilTask`) in `COE_GameMode::OnAOFinished()` to prevent `ScriptInvoker: Recursive call of Invoke!` exceptions upon completing the final AO objective.
- Added bounds checking in `COE_AOParams::GetLocation()`, null-pointer guards in `COE_AO::~COE_AO()` and `COE_MapObjectiveAreaMarkersUI`, and subsampled safe random selection in `COE_WDG_WildernessLocationGenerator` for large flat-slot matrices (`> 32,767` entries).

---

## Base COE2 Features
- **Replayability** - Dynamic generation of AOs
- **Increased cooperativity** - Game mode is structured in (_briefing_)\*, execution, exfiltration, (_debriefing_)\* and intermission
- **Ingame Configurability** - Scenario and AOs can be configured ingame by a votable commander role
- **Compatibility** - Designed to be compatible with modded factions out of the box

\* Not yet implemented

## Workshop & Mods JSON

- Fork Workshop (`COE2_WDGEdition`): https://reforger.armaplatform.com/workshop/6B08FE86C6CE075E
- Original COE2 repository: https://github.com/Kexanone/COE2_AR
- Original COE2 Workshop link: https://reforger.armaplatform.com/workshop/60926835F4A7B0CA

```json
{
    "modId": "6B08FE86C6CE075E",
    "name": "COE2_WDGEdition"
}
```

## Scenario IDs

- COE2 Arland: `"{F239FD0036BD2C1E}Missions/COE2_Arland.conf"`
- COE2 Everon: `"{EE676FAB9DFA4CF7}Missions/COE2_Eden.conf"`
- COE2 Kolguyev: `"{4D4780DB775BFF64}Missions/COE2_Cain.conf"`

## Mission Header

```json
"missionHeader":
{
    "m_sCOE_DefaultPlayerFactionKey": "",
    "m_sCOE_DefaultEnemyFactionKey": "",
    "m_sCOE_DefaultCivilianFactionKey": "",
    "m_eCOE_DefaultEnemyAiSkill": 50,
    "m_fCOE_DefaultAORadius": -1,
    "m_iCOE_DefaultMinEnemyAICount": -1,
    "m_fCOE_DefaultEnemyAICountMultiplier": -1,
    "m_iCOE_EnemyArmedVehicleCount": 0,
    "m_bCOE_EnemySupportEnabled": false,
    "m_fCOE_MinEnemyReinforcementTime": 5,
    "m_fCOE_MaxEnemyReinforcementTime": 15,
    "m_bCOE_CiviliansEnabled": true,
    "m_bCOE_CommanderBecomesGM": false,
    "m_bCOE_AutorecruitAI": true
}
```

## Optional Addons and Scenario IDs

- COE2 Anizay:
    - https://reforger.armaplatform.com/workshop/65734D75BC584950
    - `"{C36DE963B8856E2B}Missions/COE2_Anizay.conf"`
- COE2 Chernarus:
    - https://reforger.armaplatform.com/workshop/61C773CD9CF0560F
    - `"{FB11D7259EE9186D}Missions/COE2_Chernarus.conf"`
- COE2 Fallujah:
    - https://reforger.armaplatform.com/workshop/21209DA9CF32FBE9
    - `"{B70881ACF0DB5033}Missions/COE2_Fallujah.conf"`
- COE2 Khanh Trung:
    - https://reforger.armaplatform.com/workshop/61C57D80C78AE1C1
    - `"{9BA76CEE010CCF5C}Missions/COE2_KhanhTrung.conf"`
- COE2 Kunar Province:
    - https://reforger.armaplatform.com/workshop/61BB79ADF3596AEA
    - `"{8DAFAB41500D7985}Missions/COE2_Kunar.conf"`
- COE2 Mogadishu:
    - https://reforger.armaplatform.com/workshop/61C80A73A70724EE
    - `"{9166343CE3B6C085}Missions/COE2_Mogadishu.conf"`
- COE2 Mussalo:
    - https://reforger.armaplatform.com/workshop/61C7786BB6B29693
    - `"{6EADDAED4B365710}Missions/COE2_Mussalo.conf"`
- COE2 Nizla Island:
    - https://reforger.armaplatform.com/workshop/6649632799B81411
    - `"{A168E25F63A7DD82}Missions/COE2_NizlaIsland.conf"`
- COE2 Novka:
    - https://reforger.armaplatform.com/workshop/65E57B4395A36FE9
    - `"{9728C488D74C7CF5}Missions/COE2_Novka.conf"`
- COE2 Ruha:
    - https://reforger.armaplatform.com/workshop/65EB440190E0B2DF
    - `"{645FDAD743C488D4}Missions/COE2_Ruha.conf"`
- COE2 Worthy Islands:
    - https://reforger.armaplatform.com/workshop/61C769418AA32E81
    - `"{CC1F3802A3EDDBD1}Missions/COE2_WorthyIslands.conf"`
- COE2 Zimnitrita:
    - https://reforger.armaplatform.com/workshop/6311625CDE04C97B
    - `"{8E801F0D8414B499}Missions/COE2_Zimnitrita.conf"`

## Community Addons and Scenario IDs

- COE2 Armenhof:
    - https://reforger.armaplatform.com/workshop/694354A25436615C
    - `"{E6A8B6AE7085F010}Missions/COE2_Armenhof.conf"`
- COE2 Bad Orb:
    - https://reforger.armaplatform.com/workshop/68E004E05029F56A
    - `"{E9FC6D7C36631E27}Missions/COE2_BadOrb.conf"`
- COE2 Belleau Wood:
    - https://reforger.armaplatform.com/workshop/6710196714C33712
    - `"{6CEBAC1C6E73A083}Missions/COE2_BelleauWood.conf"`
- COE2 Faircroft Islands:
    - https://reforger.armaplatform.com/workshop/68FF69F743919FF2
    - `"{CC469DCCF4F5D6B5}Missions/COE2_Faircroft.conf"`
- COE2 Gogland:
	- https://reforger.armaplatform.com/workshop/69AF4C2617D7D41E
	- `"{1DA238154C5DE4FF}Missions/COE2_Gogland.conf"`
- COE2 Ogami Island:
	- https://reforger.armaplatform.com/workshop/69A54B761D9B14AC
	- `"{372B763C3A6E9C47}Missions/COE2_Ogami.conf"`
- COE2 Serhiivka:
    - https://reforger.armaplatform.com/workshop/688739EDF5FF6043
    - `"{DCEECBDE7E21AB90}Missions/COE2_Serhiivka.conf"`

## Submitting Issues

Please use our [Issue Tracker](https://github.com/Kexanone/COE2_AR/issues/new/choose) to report a bug, propose a feature, or suggest changes to the existing ones.

## Acknowledgements
- **Kex (Kexanone)** for creating [Combat Ops Enhanced 2 (COE2)](https://github.com/Kexanone/COE2_AR), which this `COE2_WDG` fork builds upon.
- **mbrdmn** for [Dynamic Recon Ops](https://steamcommunity.com/workshop/filedetails/?id=722652837).
- Includes OST from [Arma Licensed Data Pack A2 and A2OADLC](https://www.bohemia.net/community/licenses/licensed-data-packages).
- Includes parachute model from [Arma 2 Sample Models](https://www.bohemia.net/community/licenses/licensed-data-packages).

## License
This mission is licensed under the Arma Public License Share Alike ([APL-SA](https://github.com/Kexanone/COE2_AR/blob/main/LICENSE.md)), in compliance with the upstream COE2 license.
