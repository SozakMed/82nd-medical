// 82nd Medical (MED82_Medical) - derived from / extending ACE Anvil
// Copyright (C) 2024 acemod
// Copyright (C) 2026 82nd Medical mod authors
// Modified by the 82nd Medical mod authors, 2026: Modifies ACE_Medical_NetworkComponent to surface MED82 patient state notification data.
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

modded class ACE_Medical_NetworkComponent : ScriptComponent
{
	override protected bool GetPatientStateNotificationData(ACE_Medical_CharacterContext patientContext, ENotification type, out int param1, out int param2)
	{
		if (super.GetPatientStateNotificationData(patientContext, type, param1, param2))
			return true;

		if (!patientContext || !patientContext.m_pObject)
			return false;

		switch (type)
		{
			case ENotification.MED82_VASCULAR_ACCESS_STATUS:
			{
				MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(patientContext.m_pObject.FindComponent(MED82_AccessComponent));
				if (!accessComp)
					return false;

				param1 = accessComp.GetIVLineCount();
				param2 = accessComp.GetIOLineCount();
				return true;
			}

			case ENotification.MED82_AED_RHYTHM_ANALYZE:
			{
				MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(patientContext.m_pObject.FindComponent(MED82_CardiacComponent));
				if (!cardiacComp)
					return false;

				cardiacComp.UpdateRhythmFromVitals();
				param1 = cardiacComp.GetRhythm();
				if (cardiacComp.IsShockableRhythm())
					param2 = 1;
				else
					param2 = 0;
				return true;
			}
		}

		return false;
	}
}
