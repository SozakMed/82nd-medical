// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_Settings
{
	static const bool m_bRequireVascularAccessForSaline = true;
	static const float m_fIV20GFlowRateMultiplier = 0.6;
	static const float m_fIV16GFlowRateMultiplier = 1.0;
	static const float m_fIOFAST1FlowRateMultiplier = 1.5;
	static const float m_fFlowRateReferenceHR = 80.0;
	static const float m_fDefibBaseROSCChance = 0.45;
	static const float m_fShockCooldownSeconds = 8.0;
	static const bool m_bAllowShockHealthyInduceVF = true;
	static const float m_fBaseInfusionFlowMLPerSec = 12.5;
	static const float m_fTXAMaxClottingBoost = 0.55;
	static const bool m_bEnableAmmoniumCarbonate = true;
	static const float m_fAmiodaroneBradycardiaChance = 0.3333;
	static const float m_fLidocaineBradycardiaChance = 0.15;
	static const bool m_bEnableSurgerySimulation = true;
	static const float m_fSevereInjuryBleedPctPerMin = 1.0;
	static const float m_fBrokenBoneBleedPctPerMin = 1.0;
	static const float m_fBrokenBonePainRatePctPerSec = 0.25;
	static const float m_fPainPassOutThresholdPct = 80.0;
	static const float m_fSevereInjuryDamageThreshold = 35.0;
	static const float m_fBrokenBoneDamageThreshold = 30.0;
	static const bool m_bEnableSensoryFeedback = true;
	static const float m_fSensoryFeedbackIntensity = 1.0;
}
