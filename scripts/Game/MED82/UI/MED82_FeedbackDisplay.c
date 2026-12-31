// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_FeedbackDisplay : SCR_InfoDisplayExtended
{
	protected static const float LERP_SPEED = 4.5;
	protected static const float SPO2_HYPOXIA_START = 92.0;
	protected static const float SPO2_HYPOXIA_SEVERE = 72.0;
	protected static const float BLOOD_LOSS_START = 0.70;
	protected static const float BLOOD_LOSS_SEVERE = 0.30;

	protected SCR_ChimeraCharacter m_ControlledCharacter;
	protected SCR_CharacterControllerComponent m_CharController;
	protected SCR_CharacterDamageManagerComponent m_DamageManager;
	protected ACE_Medical_VitalsComponent m_VitalsComponent;

	protected Widget m_wFeedbackRoot;
	protected ImageWidget m_wBloodLossVignette;
	protected ImageWidget m_wHypoxiaVignette;
	protected Widget m_wStatusBannerFrame;
	protected ImageWidget m_wStatusCueBg;
	protected TextWidget m_wStatusCueText;

	protected float m_fCurBloodLoss = 0;
	protected float m_fCurHypoxia = 0;
	protected float m_fPulseTimer = 0;

	override void DisplayStartDraw(IEntity owner)
	{
		super.DisplayStartDraw(owner);

		if (!m_wRoot)
			return;

		m_wFeedbackRoot = m_wRoot.FindAnyWidget("FeedbackRoot");
		m_wBloodLossVignette = ImageWidget.Cast(m_wRoot.FindAnyWidget("BloodLossVignette"));
		m_wHypoxiaVignette = ImageWidget.Cast(m_wRoot.FindAnyWidget("HypoxiaVignette"));
		m_wStatusBannerFrame = m_wRoot.FindAnyWidget("StatusBannerFrame");
		m_wStatusCueBg = ImageWidget.Cast(m_wRoot.FindAnyWidget("StatusCueBg"));
		m_wStatusCueText = TextWidget.Cast(m_wRoot.FindAnyWidget("StatusCueText"));

		ResetAllVisuals();
		CacheCharacterComponents(owner);
	}

	override void DisplayStopDraw(IEntity owner)
	{
		ResetAllVisuals();
		ClearCharacterComponents();
		super.DisplayStopDraw(owner);
	}

	override void DisplayControlledEntityChanged(IEntity from, IEntity to)
	{
		super.DisplayControlledEntityChanged(from, to);
		ResetAllVisuals();
		CacheCharacterComponents(to);
	}

	override protected void DisplayOnSuspended()
	{
		super.DisplayOnSuspended();
		if (m_wFeedbackRoot)
			m_wFeedbackRoot.SetVisible(false);
	}

	override protected void DisplayOnResumed()
	{
		super.DisplayOnResumed();
		if (m_wFeedbackRoot)
			m_wFeedbackRoot.SetVisible(true);
	}

	protected void CacheCharacterComponents(IEntity entity)
	{
		ClearCharacterComponents();

		m_ControlledCharacter = SCR_ChimeraCharacter.Cast(entity);
		if (!m_ControlledCharacter)
			return;

		m_CharController = SCR_CharacterControllerComponent.Cast(m_ControlledCharacter.GetCharacterController());
		m_DamageManager = SCR_CharacterDamageManagerComponent.Cast(m_ControlledCharacter.GetDamageManager());
		m_VitalsComponent = ACE_Medical_VitalsComponent.Cast(m_ControlledCharacter.FindComponent(ACE_Medical_VitalsComponent));
	}

	protected void ClearCharacterComponents()
	{
		m_ControlledCharacter = null;
		m_CharController = null;
		m_DamageManager = null;
		m_VitalsComponent = null;
	}

	protected void ResetAllVisuals()
	{
		m_fCurBloodLoss = 0;
		m_fCurHypoxia = 0;
		m_fPulseTimer = 0;

		ApplyVignetteWidget(m_wBloodLossVignette, 0, 0);
		ApplyVignetteWidget(m_wHypoxiaVignette, 0, 0);

		if (m_wStatusBannerFrame)
			m_wStatusBannerFrame.SetVisible(false);
	}

	override void DisplayUpdate(IEntity owner, float timeSlice)
	{
		super.DisplayUpdate(owner, timeSlice);

		if (!m_wRoot || !m_ControlledCharacter || !m_CharController)
			return;

		bool feedbackEnabled = MED82_Settings.m_bEnableSensoryFeedback;
		float intensityScale = Math.Clamp(MED82_Settings.m_fSensoryFeedbackIntensity, 0.0, 1.0);

		if (!feedbackEnabled || intensityScale <= 0.001 || m_CharController.GetLifeState() != ECharacterLifeState.ALIVE)
		{
			if (m_wFeedbackRoot)
				m_wFeedbackRoot.SetVisible(false);
			return;
		}

		if (m_wFeedbackRoot)
			m_wFeedbackRoot.SetVisible(true);

		m_fPulseTimer += timeSlice;
		float step = Math.Clamp(timeSlice * LERP_SPEED, 0.0, 1.0);

		string cueKey = "";

		float targetHypoxia = 0;
		float spo2 = ReadEffectiveSpO2();
		if (spo2 > 0 && spo2 < SPO2_HYPOXIA_START)
		{
			float hypoxiaNorm = Math.Clamp((SPO2_HYPOXIA_START - spo2) / (SPO2_HYPOXIA_START - SPO2_HYPOXIA_SEVERE), 0.0, 1.0);
			float breathPulse = 0.85 + 0.15 * Math.Sin(m_fPulseTimer * 2.4);
			targetHypoxia = hypoxiaNorm * 0.65 * breathPulse;

			if (cueKey.IsEmpty() && hypoxiaNorm >= 0.25)
				cueKey = "#MED82-Feedback_Hypoxia";
		}

		float targetBloodLoss = 0;
		if (m_DamageManager)
		{
			SCR_CharacterBloodHitZone bloodHZ = m_DamageManager.GetBloodHitZone();
			if (bloodHZ)
			{
				float bloodScaled = bloodHZ.GetHealthScaled();
				if (bloodScaled < BLOOD_LOSS_START)
				{
					float lossNorm = Math.Clamp((BLOOD_LOSS_START - bloodScaled) / (BLOOD_LOSS_START - BLOOD_LOSS_SEVERE), 0.0, 1.0);
					targetBloodLoss = lossNorm * 0.60;

					if (cueKey.IsEmpty() && lossNorm >= 0.35)
						cueKey = "#MED82-Feedback_LowBlood";
				}
			}
		}

		m_fCurHypoxia = Math.Lerp(m_fCurHypoxia, targetHypoxia * intensityScale, step);
		m_fCurBloodLoss = Math.Lerp(m_fCurBloodLoss, targetBloodLoss * intensityScale, step);

		ApplyVignetteWidget(m_wBloodLossVignette, m_fCurBloodLoss, m_fCurBloodLoss * 0.85);
		ApplyVignetteWidget(m_wHypoxiaVignette, m_fCurHypoxia, m_fCurHypoxia * 0.80);

		UpdateStatusCue(cueKey);
	}

	protected float ReadEffectiveSpO2()
	{
		if (m_VitalsComponent)
		{
			float directSpO2 = m_VitalsComponent.GetSpO2();
			if (directSpO2 > 1.0)
				return directSpO2;
		}

		return 0;
	}

	protected void ApplyVignetteWidget(ImageWidget widget, float opacity, float maskProgress)
	{
		if (!widget)
			return;

		bool active = opacity > 0.005;
		widget.SetEnabled(active);
		widget.SetVisible(active);
		if (active)
		{
			widget.SetOpacity(Math.Clamp(opacity, 0.0, 1.0));
			widget.SetMaskProgress(Math.Clamp(maskProgress, 0.0, 1.0));
		}
	}

	protected void UpdateStatusCue(string cueKey)
	{
		if (!m_wStatusBannerFrame || !m_wStatusCueText)
			return;

		if (cueKey.IsEmpty())
		{
			m_wStatusBannerFrame.SetVisible(false);
			return;
		}

		m_wStatusCueText.SetText(cueKey);
		m_wStatusBannerFrame.SetVisible(true);
		if (m_wStatusCueBg)
			m_wStatusCueBg.SetVisible(true);
	}
}
