// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_PatientMonitorMenu : ChimeraMenuBase
{
	protected static SCR_ChimeraCharacter s_PendingTarget;

	protected SCR_ChimeraCharacter m_TargetPatient;
	protected MED82_MonitorSyncComponent m_SyncComponent;
	protected ref array<ref MED82_MenuButtonHandler> m_aButtonHandlers = {};
	protected Widget m_wTreatmentFocus;
	protected Widget m_wCloseFocus;

	protected TextWidget m_wHeaderTitle;
	protected ImageWidget m_wRhythmBannerBg;
	protected TextWidget m_wRhythmBannerText;
	protected TextWidget m_wMonHR;
	protected TextWidget m_wMonSpO2;
	protected TextWidget m_wMonBP;
	protected TextWidget m_wMonEtCO2;
	protected TextWidget m_wMonRR;

	static MED82_PatientMonitorMenu OpenForPatient(SCR_ChimeraCharacter target)
	{
		if (!target)
			target = SCR_ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());

		if (!target)
			return null;

		s_PendingTarget = target;
		MenuManager menuMgr = GetGame().GetMenuManager();
		if (!menuMgr)
			return null;

		return MED82_PatientMonitorMenu.Cast(menuMgr.OpenDialog(ChimeraMenuPreset.MED82_PatientMonitorMenu, DialogPriority.INFORMATIVE, 0, true));
	}

	override void OnMenuOpen()
	{
		super.OnMenuOpen();

		m_TargetPatient = s_PendingTarget;
		s_PendingTarget = null;

		if (!m_TargetPatient)
			m_TargetPatient = SCR_ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());

		BindWidgets();
		BindButtons();

		InputManager inputMgr = GetGame().GetInputManager();
		if (inputMgr)
			inputMgr.AddActionListener("MenuBack", EActionTrigger.DOWN, Close);

		m_SyncComponent = MED82_MonitorSyncComponent.GetLocalInstance();
		if (m_SyncComponent && m_TargetPatient)
		{
			m_SyncComponent.GetOnSnapshotUpdated().Insert(OnSnapshotUpdated);
			m_SyncComponent.SubscribePatient(m_TargetPatient);
		}

		UpdateHeader();

		Widget root = GetRootWidget();
		if (root)
		{
			Widget treatmentBtn = root.FindAnyWidget("BtnOpenTreatmentMenu");
			if (treatmentBtn)
			{
				treatmentBtn.ClearFlags(WidgetFlags.NOFOCUS);
				treatmentBtn.SetNavigation(WidgetNavigationDirection.LEFT, WidgetNavigationRuleType.WRAP, string.Empty);
				treatmentBtn.SetNavigation(WidgetNavigationDirection.RIGHT, WidgetNavigationRuleType.WRAP, string.Empty);
				if (GetGame())
				{
					WorkspaceWidget workspace = GetGame().GetWorkspace();
					if (workspace)
						workspace.SetFocusedWidget(treatmentBtn);
				}
			}

			Widget closeBtn = root.FindAnyWidget("BtnCloseMonitor");
			if (closeBtn)
			{
				closeBtn.ClearFlags(WidgetFlags.NOFOCUS);
				closeBtn.SetNavigation(WidgetNavigationDirection.LEFT, WidgetNavigationRuleType.WRAP, string.Empty);
				closeBtn.SetNavigation(WidgetNavigationDirection.RIGHT, WidgetNavigationRuleType.WRAP, string.Empty);
			}

			m_wTreatmentFocus = root.FindAnyWidget("BtnOpenTreatmentMenu_Focus");
			m_wCloseFocus = root.FindAnyWidget("BtnCloseMonitor_Focus");
		}
	}

	override void OnMenuClose()
	{
		if (GetGame())
		{
			InputManager inputMgr = GetGame().GetInputManager();
			if (inputMgr)
				inputMgr.RemoveActionListener("MenuBack", EActionTrigger.DOWN, Close);
		}

		if (m_SyncComponent)
		{
			m_SyncComponent.GetOnSnapshotUpdated().Remove(OnSnapshotUpdated);
			m_SyncComponent.UnsubscribePatient();
		}

		foreach (MED82_MenuButtonHandler handler : m_aButtonHandlers)
		{
			if (!handler)
				continue;
			handler.GetOnClicked().Remove(OnButtonClicked);
			handler.GetOnFocused().Remove(OnButtonFocused);
			handler.GetOnFocusLost().Remove(OnButtonFocusLost);
		}
		m_aButtonHandlers.Clear();
		m_TargetPatient = null;

		super.OnMenuClose();
	}

	protected void BindWidgets()
	{
		Widget root = GetRootWidget();
		if (!root)
			return;

		m_wHeaderTitle = TextWidget.Cast(root.FindAnyWidget("TxtMonitorHeader"));
		m_wRhythmBannerBg = ImageWidget.Cast(root.FindAnyWidget("ImgRhythmBannerBg"));
		m_wRhythmBannerText = TextWidget.Cast(root.FindAnyWidget("TxtRhythmBanner"));
		m_wMonHR = TextWidget.Cast(root.FindAnyWidget("ValMonHR"));
		m_wMonSpO2 = TextWidget.Cast(root.FindAnyWidget("ValMonSpO2"));
		m_wMonBP = TextWidget.Cast(root.FindAnyWidget("ValMonBP"));
		m_wMonEtCO2 = TextWidget.Cast(root.FindAnyWidget("ValMonEtCO2"));
		m_wMonRR = TextWidget.Cast(root.FindAnyWidget("ValMonRR"));
	}

	protected void BindButtons()
	{
		RegisterButton("BtnOpenTreatmentMenu", "OPEN_TREATMENT");
		RegisterButton("BtnCloseMonitor", "CLOSE");
	}

	protected void RegisterButton(string widgetName, string buttonId)
	{
		Widget root = GetRootWidget();
		if (!root)
			return;

		Widget btn = root.FindAnyWidget(widgetName);
		if (!btn)
			return;

		MED82_MenuButtonHandler handler = new MED82_MenuButtonHandler(buttonId);
		handler.GetOnClicked().Insert(OnButtonClicked);
		handler.GetOnFocused().Insert(OnButtonFocused);
		handler.GetOnFocusLost().Insert(OnButtonFocusLost);
		btn.AddHandler(handler);
		m_aButtonHandlers.Insert(handler);
	}

	protected void OnButtonFocused(string buttonId)
	{
		SetFocusOverlay(buttonId, true);
	}

	protected void OnButtonFocusLost(string buttonId)
	{
		SetFocusOverlay(buttonId, false);
	}

	protected void SetFocusOverlay(string buttonId, bool show)
	{
		Widget overlay = m_wCloseFocus;
		if (buttonId == "OPEN_TREATMENT")
			overlay = m_wTreatmentFocus;

		if (!overlay)
			return;

		if (show)
			overlay.SetOpacity(1);
		else
			overlay.SetOpacity(0);
	}

	protected void OnButtonClicked(string buttonId)
	{
		if (buttonId == "CLOSE")
		{
			Close();
			return;
		}

		if (buttonId == "OPEN_TREATMENT")
		{
			SCR_ChimeraCharacter target = m_TargetPatient;
			Close();
			MED82_MedicalMenu.OpenForPatient(target);
		}
	}

	protected void UpdateHeader()
	{
		if (!m_wHeaderTitle || !m_TargetPatient)
			return;

		string name = "Casualty";
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
		{
			int playerId = playerMgr.GetPlayerIdFromControlledEntity(m_TargetPatient);
			if (playerId > 0)
				name = playerMgr.GetPlayerName(playerId);
		}

		m_wHeaderTitle.SetText(string.Format("82ND LIVE MONITOR - %1", name));
	}

	protected void OnSnapshotUpdated(MED82_MonitorSnapshot snap)
	{
		if (!snap)
			return;

		if (m_wMonHR)
			m_wMonHR.SetText(string.Format("%1", Math.Round(snap.m_fHeartRate)));

		if (m_wMonSpO2)
			m_wMonSpO2.SetText(string.Format("%1%%", Math.Round(snap.m_fSpO2)));

		if (m_wMonBP)
		{
			m_wMonBP.SetText(string.Format("%1/%2", Math.Round(snap.m_fSystolicBP), Math.Round(snap.m_fDiastolicBP)));
			if (snap.m_fSystolicBP < 90.0)
				m_wMonBP.SetColor(Color(1.0, 0.65, 0.15, 1.0));
			else
				m_wMonBP.SetColor(Color(0.95, 0.96, 0.98, 1.0));
		}

		if (m_wMonEtCO2)
			m_wMonEtCO2.SetText(string.Format("%1", Math.Round(snap.m_fEtCO2)));

		if (m_wMonRR)
			m_wMonRR.SetText(string.Format("RR %1", Math.Round(snap.m_fRespiratoryRate)));

		if (m_wRhythmBannerText)
			m_wRhythmBannerText.SetText(MED82_MonitorSnapshot.GetRhythmLabel(snap.m_iCardiacRhythm));

		if (m_wRhythmBannerBg)
		{
			if (snap.m_iCardiacRhythm == MED82_ECardiacRhythm.SINUS)
				m_wRhythmBannerBg.SetColor(Color(0.10, 0.45, 0.22, 1.0));
			else if (MED82_MonitorSnapshot.IsShockableRhythm(snap.m_iCardiacRhythm))
				m_wRhythmBannerBg.SetColor(Color(0.85, 0.30, 0.08, 1.0));
			else if (snap.m_iCardiacRhythm == MED82_ECardiacRhythm.SINUS_BRADYCARDIA
				|| snap.m_iCardiacRhythm == MED82_ECardiacRhythm.SINUS_TACHYCARDIA)
				m_wRhythmBannerBg.SetColor(Color(0.75, 0.52, 0.10, 1.0));
			else
				m_wRhythmBannerBg.SetColor(Color(0.72, 0.08, 0.12, 1.0));
		}
	}
}
