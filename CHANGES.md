# 82nd Medical (MED82_Medical) — Summary of Modifications vs. ACE Anvil

Per **GNU General Public License Version 2, Section 2(a)**, this document summarizes all modifications and extensions made by the **82nd Medical mod authors (2026)** to **ACE Anvil** (`https://github.com/acemod/ACE-Anvil`, `Copyright (C) 2024 acemod`).

Every script file under `scripts/Game/MED82/` also carries an inline GPL v2+ copyright header, and every ACE-derived/modding/extending script carries a file-level `Modified by the 82nd Medical mod authors, 2026` notice.

---

## 1. Modified / Extended ACE Anvil Script Files (17 files)

| File | ACE Base Class / Enum | Modification Summary (2026) |
|---|---|---|
| `scripts/Game/MED82/Editor/MED82_CardiacComponent_GM.c` | `modded class ACE_Medical_CardiacArrestState` | Hooks `OnEnter`/`OnExit` to synchronize MED82 cardiac rhythms and arrest state with Game Master tools. |
| `scripts/Game/MED82/Helpers/ACE_AnimationHelperConfig.c` | `class ACE_AnimationHelperConfig : ACE_AnimationHelpersConfig` | Adds compatibility shim for singular `ACE_AnimationHelperConfig` root class in patched animation helper configs. |
| `scripts/Game/MED82/Helpers/ACE_EAnimationHelperID.c` | `modded enum ACE_EAnimationHelperID` | Extends helper ID enum with MED82 procedure animation helpers (AED pads, Surgical Kit, Sternal IO, Arm/Bone Reset). |
| `scripts/Game/MED82/Helpers/MED82_TimedAnimationHelperCompartment.c` | `extends ACE_AnimationHelperCompartment` | Adds timed duration control, hand/ground prop staging, settle-to-still exit handling, and completion callbacks. |
| `scripts/Game/MED82/Medical/Blood/ACE_Medical_BloodLossDamageEffect.c` | `modded class ACE_Medical_BloodLossDamageEffect` | Applies MED82 TXA antifibrinolytic clotting reduction to effective blood loss rate. |
| `scripts/Game/MED82/Medical/Cardiac/ACE_Medical_ReviveTransition.c` | `modded class ACE_Medical_ReviveTransition` | Gates spontaneous revive transitions when MED82 cardiac arrest or shockable rhythms require defibrillation. |
| `scripts/Game/MED82/Medical/Cardiac/ACE_Medical_VitalsComponent.c` | `modded class ACE_Medical_VitalsComponent` | Integrates MED82 cardiac arrest state, CPR tracking, and drug-induced bradycardia into ACE vitals. |
| `scripts/Game/MED82/Medical/Pharma/ACE_Medical_ConsumableAmmoniumCarbonate.c` | `modded class ACE_Medical_ConsumableAmmoniumCarbonate` | Integrates MED82 cardiac/unconsciousness eligibility checks with ACE ammonium carbonate behavior. |
| `scripts/Game/MED82/Medical/Pharma/ACE_Medical_EDrugType.c` | `modded enum ACE_Medical_EDrugType` | Adds MED82 drug types (TXA, Fentanyl, Amiodarone, Lidocaine, Norepinephrine, Ondansetron, Atropine, Naloxone). |
| `scripts/Game/MED82/Medical/Pharma/ACE_Medical_IVitalState.c` | `modded class ACE_Medical_IVitalState` | Incorporates MED82 vasopressor and blood volume effects into Mean Arterial Pressure computation. |
| `scripts/Game/MED82/Medical/Pharma/ACE_Medical_MedicationComponent.c` | `modded class ACE_Medical_MedicationComponent` | Adds opioid reversal single-dose removal and MED82 medication tracking hooks. |
| `scripts/Game/MED82/Medical/Pharma/ACE_Medical_Medication_Settings.c` | `modded class ACE_Medical_Medication_Settings` | Registers pharmacokinetics and pharmacodynamics configs for all MED82 medications. |
| `scripts/Game/MED82/Medical/Pharma/ACE_Medical_VomitJob.c` | `modded class ACE_Medical_VomitJob` | Suppresses vomiting while MED82 ondansetron antiemetic effect is active. |
| `scripts/Game/MED82/Medical/Pharma/MED82_ClottingDrugEffect.c` | `extends ACE_Medical_HillDrugEffectConfig` | Implements MED82 antifibrinolytic clotting drug effect curve for TXA. |
| `scripts/Game/MED82/Medical/Pharma/MED82_ConsumableIVMedication.c` | `extends ACE_Medical_ConsumableMedication` | Requires established MED82 IV or IO vascular access before IV medication administration. |
| `scripts/Game/MED82/Network/ACE_Medical_NetworkComponent.c` | `modded class ACE_Medical_NetworkComponent` | Surfaces MED82 patient state notification data over ACE medical networking. |
| `scripts/Game/MED82/UserActions/MED82_OpenMedicalMenuUserAction.c` | `extends ACE_SelectionMenuEntry` | Adds ACE radial menu entries to open the MED82 Medical Menu and Patient Monitor. |

---

## 2. Modified ACE Anvil Config & Prefab Overrides (3 files)

- `Configs/ACE/ACE_AnimationHelpers.conf` (`49EB6E775F6E8519`) — registers 9 MED82 animation helper compartments.
- `Configs/EntityCatalog/ACE_InventoryItems_EntityCatalog_Medical.conf` (`A5E3827C546B8210`) — adds MED82 medical items to the ACE medical catalog for Arsenal/supply availability.
- `Prefabs/Items/Medicine/NaloxoneInjection/ACE_Medical_NaloxoneInjection.et` (`02DD34077F51F65E`) — updates ACE Naloxone item integration for MED82 opioid reversal.

---

## 3. Bohemia Vanilla Overrides (8 files, also patched by ACE Anvil)

- `Configs/Editor/ActionLists/Context/TempEdit.conf` — registers MED82 Game Master casualty context actions.
- `Configs/Notifications/Notifications.conf` — registers MED82 medical notifications.
- `Configs/System/chimeraInputCommon.conf` & `keyBindingMenu.conf` — registers MED82 Medical Menu keybinding.
- `Configs/System/chimeraMenus.conf` — registers `MED82_MedicalMenu` and `MED82_PatientMonitor` UI layouts.
- `Configs/Systems/ChimeraSystemsConfig.conf` — registers MED82 infusion and surgery systems.
- `Prefabs/Characters/Core/Character_Base.et` — attaches MED82 medical components (Access, Blood, Cardiac, Surgery, MonitorSync) and user actions.
- `Prefabs/Characters/Core/DefaultPlayerController.et` — attaches MED82 feedback display and input component.

---

## 4. Major New 82nd Medical Subsystems (Original Code & Assets)

- **AED Defibrillator & Cardiac Arrest System:** Rhythm analysis, charging/charged/shock state machine, 3D AED Defibrillator closed/open models, visible chest pads with clothing-aware bone attachment (`AUTO_TRANSFORM`), synchronized 3D audio, and Medical Menu status display.
- **Surgical Kit & Suturing System:** Tactical camo Surgical Kit 3D model (closed, open with needles/thread/forceps, and needle prop), custom pull-out/open/suture animation sequence, and wound closure logic.
- **Vascular Access & Infusion System:** 16G/20G IV catheters, Sternal IO with visual port, blood/plasma bags, and multi-infusion tracking.
- **Expanded Pharmacology:** TXA, Fentanyl, Amiodarone, Lidocaine, Norepinephrine, Ondansetron, Atropine Autoinjector, and Naloxone Nasal Spray.
- **Stretcher / Litter Transport:** Deployable, foldable, carriable stretcher with patient securing and vehicle loading/unloading.
- **Medical Menu & Patient Monitor UI:** Full interactive medical treatment menu, live vitals/ECG monitor, and Game Master trauma presets.
