# 82nd Medical (MED82_Medical) — Legal Notices & Third-Party Attributions

## 1. License

**82nd Medical** (`MED82_Medical`, GUID `6EF54BF0C38490F7`), `Copyright (C) 2026 82nd Medical mod authors`, is licensed under the **GNU General Public License, Version 2, or (at your option) any later version** (GPL-2.0-or-later). See [COPYING](COPYING) for the mod's copyright notice and [LICENSE](LICENSE) for the full, unmodified FSF GNU General Public License Version 2 text.

82nd Medical is an independent community modification built on top of **ACE Anvil**. It is **not** an official ACE Anvil or acemod release.

---

## 2. ACE Anvil Attribution (GNU GPL v2 or later)

82nd Medical depends on, extends, and modifies components of **ACE Anvil** (`https://github.com/acemod/ACE-Anvil`).

- **Project:** ACE Anvil — An experimental realism mod for Arma Reforger
- **Copyright:** `Copyright (C) 2024 acemod`
- **License:** GNU General Public License, Version 2, or (at your option) any later version (`https://github.com/acemod/ACE-Anvil/blob/master/LICENSE`)

### ACE Anvil Core Team (from upstream `AUTHORS`)
- BaerMitUmlaut
- Kex
- veteran29

### ACE Anvil Contributors (from upstream `AUTHORS`)
AkiKay, ArtOfWar, arc, ArwynFr, Badger 2-3, Ban4na, Caleb, denispol, DOBRO, dr_ext, dustypeek, Fedora12, Glowbal, gnif, Gruppe Adler, Jonpas, Kanf, Katalam, Khaos, KingDaddyBoyz / Price, LAxemann, LorenLuke, Mad [Hk], Martian, michy_REV19 [JP], OverlordZorn, Psycool, PuFu, Sahbazz, Searing Star, Skamdrept, Skyrbose, Smith, Spuds, TepacheLoco, TraceSnowOwl, TWYuanYu, Worst Case Scenario (WCS) Team, Zelik.

---

## 3. Non-Script Resource Files Covered by This Notice

Enfusion text resource formats (`.conf`, `.et`, `.layout`, `.asi`, `.aw`, `.acp`, `.st`, `.imageset`) do not universally support inline comment headers without risking parser or importer errors in Enfusion Workbench. Accordingly, the GPL v2 section 2(a) modification and attribution notices for all non-script resources are stated here and in [CHANGES.md](CHANGES.md):

### ACE Anvil Config & Prefab Overrides (preserving upstream ACE resource GUIDs)
Modified by the 82nd Medical mod authors, 2026:
- `Configs/ACE/ACE_AnimationHelpers.conf` (`49EB6E775F6E8519`) — registers MED82 animation helper compartments alongside ACE helpers.
- `Configs/EntityCatalog/ACE_InventoryItems_EntityCatalog_Medical.conf` (`A5E3827C546B8210`) — adds MED82 medical items to the ACE medical entity catalog.
- `Prefabs/Items/Medicine/NaloxoneInjection/ACE_Medical_NaloxoneInjection.et` (`02DD34077F51F65E`) — adapts the ACE Naloxone injection item for MED82 nasal spray / opioid reversal integration.

### ACE Anvil Derived / Inherited Helpers & Prefabs
Modified/extended by the 82nd Medical mod authors, 2026:
- `Prefabs/Helpers/MED82_*HelperCompartment.et` (9 files) — inherit from `ACE_AnimationHelperCompartment.et` for MED82 timed procedure animations (AED pads, Surgical Kit, Sternal IO, Arm/Bone Reset).
- `Assets/Helpers/Workspace/MED82_*.asi` & `MED82_AnimationHelperCompartment.aw` (10 files) — reference `ACE_AnimationHelperCompartment.ast` and ACE medical procedure animations.
- `Prefabs/Items/Medicine/MED82_IO_FAST1.et`, `MED82_IV_16G.et`, `MED82_IV_20G.et`, `Prefabs/Props/Medical/MED82_SternalIOPort_Visual.et`, `MED82_DeployedStretcher.et` — reference ACE medical models/animation graphs by resource GUID.

---

## 4. Bohemia Interactive Attribution (Arma Reforger Base Game)

**Arma Reforger** and the **Enfusion Engine** are trademarks and property of **Bohemia Interactive a.s.**

- Base-game assets, prefabs, animations, audio mixer configs, textures, and engine configs referenced by resource GUID or patched via Enfusion's override mechanism are **not** bundled in this repository and are **not** re-licensed under the GNU GPL. They remain subject to Bohemia Interactive's **Arma Reforger End User License Agreement (EULA)** and **Arma Public License Share Alike (APL-SA)** terms as applicable.
- Base-game config and prefab overrides (preserving Bohemia Interactive vanilla resource GUIDs, also patched by ACE Anvil):
  - `Configs/Editor/ActionLists/Context/TempEdit.conf` (`2C1D87DE93C77A27`)
  - `Configs/Notifications/Notifications.conf` (`7134157CA6B1FA8E`)
  - `Configs/System/chimeraInputCommon.conf` (`795184CF9AD764DB`)
  - `Configs/System/chimeraMenus.conf` (`C747AFB6B750CE9A`)
  - `Configs/System/keyBindingMenu.conf` (`4EE7794C9A3F11EF`)
  - `Configs/Systems/ChimeraSystemsConfig.conf` (`86E953538A28A98D`)
  - `Prefabs/Characters/Core/Character_Base.et` (`37578B1666981FCE`)
  - `Prefabs/Characters/Core/DefaultPlayerController.et` (`6E2BB64764E3BE9B`)
- Scripts in `scripts/Game/MED82/` that use `modded class` / `modded enum` on vanilla `SCR_*`, `CharacterCamera1stPersonVehicle`, `ENotification`, or `ChimeraMenuPreset` types contain original 82nd Medical Enforce Script code licensed under GPL v2 or later, interfacing with Bohemia Interactive's runtime API.

---

## 5. Third-Party Audio Assets

The following standalone audio files in `Sounds/Medical/` are distributed under their respective Creative Commons licenses (see also [CREDITS.md](CREDITS.md)):

- **`Sounds/Medical/MED82_AED_Charge.wav`** (AED Charging Tone)
  - Author: **Artninja** — `https://freesound.org/people/Artninja/sounds/700248/`
  - License: **Creative Commons Attribution 4.0 International (CC BY 4.0)** — `https://creativecommons.org/licenses/by/4.0/`
  - Modifications: Normalized to moderate volume (-10 dB), converted to 44.1 kHz 16-bit mono PCM WAV for Enfusion 3D spatialization.
- **`Sounds/Medical/MED82_AED_Charged.wav`** (AED Fully Charged Ready Tone)
  - Author: **SamsterBirdies** — `https://freesound.org/people/SamsterBirdies/sounds/467882/`
  - License: **Creative Commons 0 (CC0 1.0 Universal)** — Public Domain Dedication
  - Modifications: Normalized to moderate volume (-6 dB), converted to 44.1 kHz 16-bit mono PCM WAV for Enfusion 3D spatialization.
- **`Sounds/Medical/MED82_AED_Shock.wav`** (AED Defibrillation Shock Delivery)
  - Author: **reg7783** — `https://freesound.org/people/reg7783/sounds/321800/`
  - License: **Creative Commons 0 (CC0 1.0 Universal)** — Public Domain Dedication
  - Modifications: Normalized to moderate volume (-7 dB), converted to 44.1 kHz 16-bit mono PCM WAV for Enfusion 3D spatialization.

---

## Bohemia Interactive Disclaimer

This mod and repository are not affiliated with or authorized by Bohemia Interactive a.s. Bohemia Interactive, ARMA, and all associated logos and designs are trademarks or registered trademarks of Bohemia Interactive a.s. Use of Arma Reforger, Enfusion Tools, and the Arma Reforger Workshop remains subject to Bohemia Interactive's Arma Reforger EULA and Workshop Terms of Use (non-commercial, Arma-only distribution and use).
