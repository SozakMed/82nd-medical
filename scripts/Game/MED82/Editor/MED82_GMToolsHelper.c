// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

enum MED82_EGMTrainingPreset
{
	TENSION_PNEUMO = 0,
	CARDIAC_ARREST_VF = 1,
	MASSIVE_HEMORRHAGE = 2
}

sealed class MED82_GMToolsHelper
{
	static SCR_ChimeraCharacter ResolveAliveCharacter(SCR_EditableEntityComponent selectedEntity)
	{
		if (!selectedEntity)
			return null;

		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(selectedEntity.GetOwner());
		if (!character)
			return null;

		CharacterControllerComponent charCtrl = character.GetCharacterController();
		if (!charCtrl || charCtrl.GetLifeState() == ECharacterLifeState.DEAD)
			return null;

		return character;
	}

	static bool TriggerCardiacArrest(SCR_ChimeraCharacter character, MED82_ECardiacRhythm rhythm)
	{
		if (!Replication.IsServer() || !character)
			return false;

		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(character.FindComponent(MED82_CardiacComponent));
		if (!cardiacComp)
			return false;

		return cardiacComp.ForceCardiacArrestRhythmServer(rhythm);
	}

	static bool InduceTensionPneumothorax(SCR_ChimeraCharacter character, float pneumoScale = 0.85)
	{
		if (!Replication.IsServer() || !character)
			return false;

		ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(character.FindComponent(ACE_Medical_VitalsComponent));
		if (!vitals)
			return false;

		vitals.SetPneumothoraxScale(Math.Clamp(pneumoScale, 0.1, 1.0));
		vitals.SetHasTensionPneumothorax(true);

		ACE_Medical_VitalStatesSystem vitalStatesSys = ACE_Medical_VitalStatesSystem.GetInstance(character.GetWorld());
		if (vitalStatesSys)
			vitalStatesSys.Register(character);

		return true;
	}

	static bool SetBloodVolumeScaled(SCR_ChimeraCharacter character, float scaledVolume)
	{
		if (!Replication.IsServer() || !character)
			return false;

		SCR_CharacterDamageManagerComponent damageMgr = SCR_CharacterDamageManagerComponent.Cast(character.GetDamageManager());
		if (!damageMgr)
			return false;

		SCR_CharacterBloodHitZone bloodHZ = damageMgr.GetBloodHitZone();
		if (!bloodHZ)
			return false;

		bloodHZ.SetHealthScaled(Math.Clamp(scaledVolume, 0.05, 1.0));

		ACE_Medical_VitalStatesSystem vitalStatesSys = ACE_Medical_VitalStatesSystem.GetInstance(character.GetWorld());
		if (vitalStatesSys)
			vitalStatesSys.Register(character);

		return true;
	}

	static bool ApplyMassiveHemorrhage(SCR_ChimeraCharacter character, float targetBloodScaled = 0.40)
	{
		if (!Replication.IsServer() || !character)
			return false;

		SCR_CharacterDamageManagerComponent damageMgr = SCR_CharacterDamageManagerComponent.Cast(character.GetDamageManager());
		if (!damageMgr)
			return false;

		SetBloodVolumeScaled(character, targetBloodScaled);

		SCR_CharacterHitZone hipsHZ = SCR_CharacterHitZone.Cast(damageMgr.GetHitZoneByName("Hips"));
		if (hipsHZ)
			damageMgr.AddBleedingEffectOnHitZone(hipsHZ);

		SCR_CharacterHitZone rThighHZ = SCR_CharacterHitZone.Cast(damageMgr.GetHitZoneByName("RThigh"));
		if (rThighHZ)
			damageMgr.AddBleedingEffectOnHitZone(rThighHZ);

		SCR_CharacterResilienceHitZone resilienceHZ = damageMgr.GetResilienceHitZone();
		if (resilienceHZ)
			resilienceHZ.SetHealthScaled(0.15);

		return true;
	}

	static bool ApplyTrainingPreset(SCR_ChimeraCharacter character, MED82_EGMTrainingPreset preset)
	{
		if (!Replication.IsServer() || !character)
			return false;

		switch (preset)
		{
			case MED82_EGMTrainingPreset.TENSION_PNEUMO:
			{
				InduceTensionPneumothorax(character, 0.85);
				SetBloodVolumeScaled(character, 0.75);
				return true;
			}

			case MED82_EGMTrainingPreset.CARDIAC_ARREST_VF:
			{
				TriggerCardiacArrest(character, MED82_ECardiacRhythm.VF);
				return true;
			}

			case MED82_EGMTrainingPreset.MASSIVE_HEMORRHAGE:
			{
				ApplyMassiveHemorrhage(character, 0.40);
				return true;
			}
		}

		return false;
	}

	static bool FullTraumaReset(SCR_ChimeraCharacter character)
	{
		if (!Replication.IsServer() || !character)
			return false;

		MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(character.FindComponent(MED82_AccessComponent));
		if (accessComp)
			accessComp.ClearAllAccess();

		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(character.FindComponent(MED82_CardiacComponent));
		if (cardiacComp)
			cardiacComp.ResetCardiacState();

		MED82_BloodComponent bloodComp = MED82_BloodComponent.Cast(character.FindComponent(MED82_BloodComponent));
		if (bloodComp)
		{
			bloodComp.ClearAllInfusions();
			bloodComp.SetTXAClottingBoost(0.0);
		}

		MED82_SurgeryComponent surgeryComp = MED82_SurgeryComponent.Cast(character.FindComponent(MED82_SurgeryComponent));
		if (surgeryComp)
			surgeryComp.ResetSurgeryState();

		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(character.FindComponent(ACE_Medical_MedicationComponent));
		if (medComp)
			medComp.Clear();

		SCR_CharacterDamageManagerComponent damageMgr = SCR_CharacterDamageManagerComponent.Cast(character.GetDamageManager());
		if (damageMgr)
			damageMgr.FullHeal(true);

		return true;
	}

	static string BuildVitalsSummaryString(SCR_ChimeraCharacter character)
	{
		if (!character)
			return "[MED82 GM] Invalid character.";

		string infusionStr = "0 mL";
		MED82_BloodComponent bloodComp = MED82_BloodComponent.Cast(character.FindComponent(MED82_BloodComponent));
		if (bloodComp)
		{
			infusionStr = string.Format("%1 mL", Math.Round(bloodComp.GetActiveInfusionVolumeML()));
		}

		int bloodPct = 100;
		SCR_CharacterDamageManagerComponent damageMgr = SCR_CharacterDamageManagerComponent.Cast(character.GetDamageManager());
		if (damageMgr)
		{
			SCR_CharacterBloodHitZone bloodHZ = damageMgr.GetBloodHitZone();
			if (bloodHZ)
				bloodPct = Math.Round(bloodHZ.GetHealthScaled() * 100.0);
		}

		int ivCount = 0;
		int ioCount = 0;
		MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(character.FindComponent(MED82_AccessComponent));
		if (accessComp)
		{
			ivCount = accessComp.GetIVLineCount();
			ioCount = accessComp.GetIOLineCount();
		}

		string rhythmStr = "UNKNOWN";
		bool padsAttached = false;
		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(character.FindComponent(MED82_CardiacComponent));
		if (cardiacComp)
		{
			rhythmStr = MED82_MonitorSnapshot.GetRhythmLabel(cardiacComp.GetRhythm());
			padsAttached = cardiacComp.AreAEDPadsAttached();
		}

		string airwayStr = "PATENT";
		string vitalStateStr = "STABLE";
		int hr = 0;
		int spo2 = 0;
		int sysBP = 0;
		int diaBP = 0;
		ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(character.FindComponent(ACE_Medical_VitalsComponent));
		if (vitals)
		{
			vitalStateStr = MED82_MonitorSnapshot.GetVitalStateLabel(vitals.GetVitalStateID());
			hr = Math.Round(vitals.GetHeartRate());
			spo2 = Math.Round(vitals.GetSpO2());
			float meanArterialPressure = vitals.GetMeanArterialPressure();
			float pp = vitals.GetPulsePressure();
			diaBP = Math.Round(meanArterialPressure - (pp / 3.0));
			sysBP = Math.Round(diaBP + pp);

			airwayStr = BuildAirwayStatusLabel(vitals);
		}

		string partA = string.Format(
			"[MED82 GM Inspect] State: %1 | HR: %2 bpm | BP: %3/%4 | SpO2: %5%% | Rhythm: %6 (Pads: %7) | Blood: ",
			vitalStateStr, hr, sysBP, diaBP, spo2, rhythmStr, padsAttached
		);
		string partB = string.Format(
			"%1%% (Infusing: %2) | Access: %3 IV / %4 IO | Breathing: %5",
			bloodPct, infusionStr, ivCount, ioCount, airwayStr
		);
		return partA + partB;
	}

	protected static string BuildAirwayStatusLabel(ACE_Medical_VitalsComponent vitals)
	{
		string status = "";

		if (vitals.HasTensionPneumothorax())
			status = status + "TENSION-PTX ";
		else if (vitals.GetPneumothoraxScale() > 0.05)
			status = status + "PNEUMO ";

		if (status.IsEmpty())
			return "PATENT";

		return status;
	}
}
