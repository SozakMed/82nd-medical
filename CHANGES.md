# Changes from ACE Anvil

82nd Medical (Copyright (C) 2026 82nd Medical mod authors) modifies and extends ACE Anvil (https://github.com/acemod/ACE-Anvil, Copyright (C) 2024 acemod). This file lists those changes, as required by the GNU General Public License version 2, Section 2(a).

Dates are 2026.

## Modified ACE scripts

- 2026: `scripts/Game/MED82/Editor/MED82_CardiacComponent_GM.c` hooks `ACE_Medical_CardiacArrestState` OnEnter and OnExit so cardiac rhythms stay in sync with Game Master.
- 2026: `scripts/Game/MED82/Helpers/ACE_AnimationHelperConfig.c` adds a shim for the singular `ACE_AnimationHelperConfig` root class used by the animation helper configs.
- 2026: `scripts/Game/MED82/Helpers/ACE_EAnimationHelperID.c` adds helper IDs for the AED pads, surgical kit, sternal IO, and arm reset.
- 2026: `scripts/Game/MED82/Helpers/MED82_TimedAnimationHelperCompartment.c` adds timed duration, prop placement, and exit handling to `ACE_AnimationHelperCompartment`.
- 2026: `scripts/Game/MED82/Medical/Blood/ACE_Medical_BloodLossDamageEffect.c` applies the TXA clotting reduction to blood loss.
- 2026: `scripts/Game/MED82/Medical/Cardiac/ACE_Medical_ReviveTransition.c` blocks spontaneous revive when cardiac arrest or a shockable rhythm needs defibrillation.
- 2026: `scripts/Game/MED82/Medical/Cardiac/ACE_Medical_VitalsComponent.c` ties cardiac arrest, CPR, and drug bradycardia into ACE vitals.
- 2026: `scripts/Game/MED82/Medical/Pharma/ACE_Medical_ConsumableAmmoniumCarbonate.c` adds cardiac and unconsciousness checks to ammonium carbonate.
- 2026: `scripts/Game/MED82/Medical/Pharma/ACE_Medical_EDrugType.c` adds TXA, fentanyl, amiodarone, lidocaine, norepinephrine, ondansetron, atropine, and naloxone.
- 2026: `scripts/Game/MED82/Medical/Pharma/ACE_Medical_IVitalState.c` adds vasopressor and blood volume effects to mean arterial pressure.
- 2026: `scripts/Game/MED82/Medical/Pharma/ACE_Medical_MedicationComponent.c` adds opioid reversal dose removal and medication tracking.
- 2026: `scripts/Game/MED82/Medical/Pharma/ACE_Medical_Medication_Settings.c` registers the new medication configs.
- 2026: `scripts/Game/MED82/Medical/Pharma/ACE_Medical_VomitJob.c` stops vomiting while ondansetron is active.
- 2026: `scripts/Game/MED82/Medical/Pharma/MED82_ClottingDrugEffect.c` adds the TXA clotting effect, based on `ACE_Medical_HillDrugEffectConfig`.
- 2026: `scripts/Game/MED82/Medical/Pharma/MED82_ConsumableIVMedication.c` requires IV or IO access before an IV drug can be given.
- 2026: `scripts/Game/MED82/Network/ACE_Medical_NetworkComponent.c` sends patient state notification data over ACE medical networking.
- 2026: `scripts/Game/MED82/UserActions/MED82_OpenMedicalMenuUserAction.c` adds radial menu entries for the medical menu and patient monitor.

## Modified ACE configs and prefabs

- 2026: `Configs/ACE/ACE_AnimationHelpers.conf` (`49EB6E775F6E8519`) registers 9 animation helper compartments.
- 2026: `Configs/EntityCatalog/ACE_InventoryItems_EntityCatalog_Medical.conf` (`A5E3827C546B8210`) adds the new medical items to the ACE medical catalog.
- 2026: `Prefabs/Items/Medicine/NaloxoneInjection/ACE_Medical_NaloxoneInjection.et` (`02DD34077F51F65E`) updates the ACE naloxone item for opioid reversal.

## Base game overrides

These files keep the vanilla resource GUIDs. ACE Anvil also patches them.

- 2026: `Configs/Editor/ActionLists/Context/TempEdit.conf` adds Game Master casualty actions.
- 2026: `Configs/Notifications/Notifications.conf` adds medical notifications.
- 2026: `Configs/System/chimeraInputCommon.conf` and `keyBindingMenu.conf` add the medical menu keybinding.
- 2026: `Configs/System/chimeraMenus.conf` registers the medical menu and patient monitor layouts.
- 2026: `Configs/Systems/ChimeraSystemsConfig.conf` registers the infusion and surgery systems.
- 2026: `Prefabs/Characters/Core/Character_Base.et` attaches the medical components and user actions.
- 2026: `Prefabs/Characters/Core/DefaultPlayerController.et` attaches the feedback display and input component.

## New systems

- 2026: AED and cardiac arrest, including rhythm analysis, charge and shock, the AED models, chest pads, and AED audio.
- 2026: Surgical kit and suturing, including the kit model, animations, and wound closure.
- 2026: Vascular access and infusion, including IV catheters, sternal IO, blood bags, and plasma bags.
- 2026: Extra drugs listed above.
- 2026: Stretcher transport, including deploy, carry, patient securing, and vehicle loading.
- 2026: Medical menu, patient monitor, and Game Master trauma presets.
