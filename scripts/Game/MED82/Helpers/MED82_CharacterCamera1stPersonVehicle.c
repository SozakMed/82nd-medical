// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

modded class CharacterCamera1stPersonVehicle
{
	protected static const float MED82_CPR_CAMERA_PITCH_DEG = 40.0;
	protected static const float MED82_CAMERA_PITCH_BLEND_SPEED = 4.0;

	protected float m_fMED82HelperPitchRad;
	protected float m_fMED82HelperPitchScale;

	override void OnActivate(ScriptedCameraItem pPrevCamera, ScriptedCameraItemResult pPrevCameraResult)
	{
		super.OnActivate(pPrevCamera, pPrevCameraResult);

		m_fMED82HelperPitchRad = 0.0;
		m_fMED82HelperPitchScale = 0.0;

		if (!m_OwnerVehicle)
			return;

		MED82_TimedAnimationHelperCompartment medHelper = MED82_TimedAnimationHelperCompartment.Cast(m_OwnerVehicle);
		if (medHelper)
		{
			m_fMED82HelperPitchRad = medHelper.GetCameraPitchDeg() * Math.DEG2RAD;
			if (m_Input)
				m_Input.SetLookAtAngles(vector.Zero);
			return;
		}

		ACE_Medical_CPRHelperCompartment cprHelper = ACE_Medical_CPRHelperCompartment.Cast(m_OwnerVehicle);
		if (cprHelper)
		{
			m_fMED82HelperPitchRad = MED82_CPR_CAMERA_PITCH_DEG * Math.DEG2RAD;
			if (m_Input)
				m_Input.SetLookAtAngles(vector.Zero);
		}
	}

	override void OnUpdate(float pDt, out ScriptedCameraItemResult pOutResult)
	{
		super.OnUpdate(pDt, pOutResult);

		if (float.AlmostEqual(m_fMED82HelperPitchRad, 0.0))
			return;

		m_fMED82HelperPitchScale = Math.Clamp(m_fMED82HelperPitchScale + pDt * MED82_CAMERA_PITCH_BLEND_SPEED, 0.0, 1.0);
		SCR_Math3D.RotateAround(pOutResult.m_CameraTM, pOutResult.m_CameraTM[3], pOutResult.m_CameraTM[0], m_fMED82HelperPitchRad * m_fMED82HelperPitchScale, pOutResult.m_CameraTM);
	}
}
