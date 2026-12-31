// Copyright (C) 2024 acemod
// Modified by 82nd Medical mod authors, 2026
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

modded class ACE_Medical_VomitJob : ACE_IFrameJob
{
	override protected void HandleVomit()
	{
		if (m_pContext && m_pContext.m_pVitals && m_pContext.m_pVitals.MED82_IsOndansetronActive())
			return;

		super.HandleVomit();
	}
}
