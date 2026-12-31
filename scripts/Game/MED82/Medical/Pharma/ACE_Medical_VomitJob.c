// 82nd Medical (MED82_Medical) - derived from / extending ACE Anvil
// Copyright (C) 2024 acemod
// Copyright (C) 2026 82nd Medical mod authors
// Modified by the 82nd Medical mod authors, 2026: Modifies ACE_Medical_VomitJob to suppress vomiting while MED82 ondansetron antiemetic effect is active.
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

modded class ACE_Medical_VomitJob : ACE_IFrameJob
{
	override protected void HandleVomit()
	{
		if (m_pContext && m_pContext.m_pVitals && m_pContext.m_pVitals.MED82_IsOndansetronActive())
			return;

		super.HandleVomit();
	}
}
