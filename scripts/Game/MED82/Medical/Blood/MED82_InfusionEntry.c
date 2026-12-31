// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

sealed class MED82_InfusionEntry : Managed
{
	MED82_EFluidType m_eFluidType;
	float m_fVolumeRemainingML;
	float m_fTotalVolumeML;

	void MED82_InfusionEntry(MED82_EFluidType fluidType, float volumeML)
	{
		m_eFluidType = fluidType;
		m_fVolumeRemainingML = Math.Max(0.0, volumeML);
		m_fTotalVolumeML = m_fVolumeRemainingML;
	}
}
