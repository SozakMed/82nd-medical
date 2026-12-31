# Notices

## License

82nd Medical (`MED82_Medical`, GUID `6EF54BF0C38490F7`), Copyright (C) 2026 82nd Medical mod authors, is licensed under the GNU General Public License, version 2, or (at your option) any later version (GPL-2.0-or-later). See [COPYING](COPYING) for the copyright notice and [LICENSE](LICENSE) for the full, unmodified FSF GNU General Public License version 2 text.

82nd Medical is an independent community mod built on ACE Anvil. It is not an official ACE Anvil or acemod release.

## ACE Anvil

82nd Medical depends on, extends, and modifies ACE Anvil (https://github.com/acemod/ACE-Anvil).

Copyright (C) 2024 acemod
License: GNU General Public License, version 2, or (at your option) any later version (https://github.com/acemod/ACE-Anvil/blob/master/LICENSE)

### ACE Anvil core team (from upstream AUTHORS)

- BaerMitUmlaut
- Kex
- veteran29

### ACE Anvil contributors (from upstream AUTHORS)

AkiKay, ArtOfWar, arc, ArwynFr, Badger 2-3, Ban4na, Caleb, denispol, DOBRO, dr_ext, dustypeek, Fedora12, Glowbal, gnif, Gruppe Adler, Jonpas, Kanf, Katalam, Khaos, KingDaddyBoyz / Price, LAxemann, LorenLuke, Mad [Hk], Martian, michy_REV19 [JP], OverlordZorn, Psycool, PuFu, Sahbazz, Searing Star, Skamdrept, Skyrbose, Smith, Spuds, TepacheLoco, TraceSnowOwl, TWYuanYu, Worst Case Scenario (WCS) Team, Zelik.

## Non-script files

The Enfusion text formats (.conf, .et, .layout, .asi, .aw, .acp, .st, .imageset) do not all take a comment header without risking a Workbench parser error. The modification notices for those files are here and in [CHANGES.md](CHANGES.md).

### ACE config and prefab overrides

These keep the upstream ACE resource GUIDs. Modified by the 82nd Medical mod authors, 2026:

- `Configs/ACE/ACE_AnimationHelpers.conf` (`49EB6E775F6E8519`) registers the animation helper compartments.
- `Configs/EntityCatalog/ACE_InventoryItems_EntityCatalog_Medical.conf` (`A5E3827C546B8210`) adds the medical items to the ACE medical catalog.
- `Prefabs/Items/Medicine/NaloxoneInjection/ACE_Medical_NaloxoneInjection.et` (`02DD34077F51F65E`) adapts the ACE naloxone item for opioid reversal.

### ACE derived helpers and prefabs

Modified by the 82nd Medical mod authors, 2026:

- `Prefabs/Helpers/MED82_*HelperCompartment.et` (9 files) inherit from `ACE_AnimationHelperCompartment.et`.
- `Assets/Helpers/Workspace/MED82_*.asi` and `MED82_AnimationHelperCompartment.aw` (10 files) reference `ACE_AnimationHelperCompartment.ast` and ACE medical animations.
- `Prefabs/Items/Medicine/MED82_IO_FAST1.et`, `MED82_IV_16G.et`, `MED82_IV_20G.et`, `Prefabs/Props/Medical/MED82_SternalIOPort_Visual.et`, and `MED82_DeployedStretcher.et` reference ACE medical models and animation graphs by resource GUID.

## Bohemia Interactive

Arma Reforger and the Enfusion Engine are trademarks and property of Bohemia Interactive a.s.

Base game assets, prefabs, animations, audio configs, textures, and engine configs referenced by resource GUID, or patched by override, are not bundled here and are not relicensed under the GNU GPL. They stay under the Arma Reforger End User License Agreement (EULA) and the Arma Public License Share Alike (APL-SA), as applicable.

Base game config and prefab overrides, keeping the vanilla resource GUIDs (also patched by ACE Anvil):

- `Configs/Editor/ActionLists/Context/TempEdit.conf` (`2C1D87DE93C77A27`)
- `Configs/Notifications/Notifications.conf` (`7134157CA6B1FA8E`)
- `Configs/System/chimeraInputCommon.conf` (`795184CF9AD764DB`)
- `Configs/System/chimeraMenus.conf` (`C747AFB6B750CE9A`)
- `Configs/System/keyBindingMenu.conf` (`4EE7794C9A3F11EF`)
- `Configs/Systems/ChimeraSystemsConfig.conf` (`86E953538A28A98D`)
- `Prefabs/Characters/Core/Character_Base.et` (`37578B1666981FCE`)
- `Prefabs/Characters/Core/DefaultPlayerController.et` (`6E2BB64764E3BE9B`)

Scripts in `scripts/Game/MED82/` that use `modded class` or `modded enum` on vanilla `SCR_*`, `CharacterCamera1stPersonVehicle`, `ENotification`, or `ChimeraMenuPreset` types are original 82nd Medical code under GPL v2 or later, and they call the Bohemia runtime API.

## Audio

These files in `Sounds/Medical/` keep their Creative Commons licenses. See also [CREDITS.md](CREDITS.md).

- `Sounds/Medical/MED82_AED_Charge.wav`, charging tone
  - Author: Artninja, https://freesound.org/people/Artninja/sounds/700248/
  - License: Creative Commons Attribution 4.0 International (CC BY 4.0), https://creativecommons.org/licenses/by/4.0/
  - Changed: normalized to -10 dB and converted to 44.1 kHz 16-bit mono PCM WAV.
- `Sounds/Medical/MED82_AED_Charged.wav`, ready tone
  - Author: SamsterBirdies, https://freesound.org/people/SamsterBirdies/sounds/467882/
  - License: Creative Commons 0 (CC0 1.0 Universal)
  - Changed: normalized to -6 dB and converted to 44.1 kHz 16-bit mono PCM WAV.
- `Sounds/Medical/MED82_AED_Shock.wav`, shock sound
  - Author: reg7783, https://freesound.org/people/reg7783/sounds/321800/
  - License: Creative Commons 0 (CC0 1.0 Universal)
  - Changed: normalized to -7 dB and converted to 44.1 kHz 16-bit mono PCM WAV.

## Bohemia Interactive Disclaimer

This mod and repository are not affiliated with or authorized by Bohemia Interactive a.s. Bohemia Interactive, ARMA, and all associated logos and designs are trademarks or registered trademarks of Bohemia Interactive a.s. Use of Arma Reforger, Enfusion Tools, and the Arma Reforger Workshop remains subject to Bohemia Interactive's Arma Reforger EULA and Workshop Terms of Use (non-commercial, Arma-only distribution and use).
