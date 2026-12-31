// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

enum MED82_EMenuTab
{
	ACCESS = 0,
	FLUIDS = 1,
	IV_MEDS = 2,
	MEDS = 3,
	AED = 4
}

sealed class MED82_MedicalMenu : ChimeraMenuBase
{
	protected static const int ACTION_SLOT_COUNT = 7;
	protected static const int PINNED_VITALS_SLOT = 6;

	protected static SCR_ChimeraCharacter s_PendingTarget;

	protected SCR_ChimeraCharacter m_TargetPatient;
	protected MED82_MonitorSyncComponent m_SyncComponent;
	protected ECharacterHitZoneGroup m_eSelectedGroup = ECharacterHitZoneGroup.UPPERTORSO;
	protected MED82_EMenuTab m_eActiveTab = MED82_EMenuTab.ACCESS;

	protected ref array<ref MED82_MenuButtonHandler> m_aButtonHandlers = {};

	protected TextWidget m_wPatientName;
	protected TextWidget m_wVitalStateBadge;
	protected ImageWidget m_wVitalStateBg;

	protected ImageWidget m_wIndHead;
	protected ImageWidget m_wIndChest;
	protected ImageWidget m_wIndLeftArm;
	protected ImageWidget m_wIndRightArm;
	protected ImageWidget m_wIndLeftLeg;
	protected ImageWidget m_wIndRightLeg;

	protected TextWidget m_wValHR;
	protected TextWidget m_wValBP;
	protected TextWidget m_wValSpO2;
	protected TextWidget m_wValRR;
	protected TextWidget m_wValEtCO2;
	protected TextWidget m_wValRhythm;
	protected TextWidget m_wValAccessSummary;
	protected TextWidget m_wValFlowRate;
	protected TextWidget m_wValAirwayAlerts;
	protected RichTextWidget m_wTreatmentLog;

	protected TextWidget m_wSelectedPartTitle;
	protected TextWidget m_wSelectedPartStatus;

	protected TextWidget m_wOverviewFatal;
	protected TextWidget m_wOverviewBleeding;
	protected TextWidget m_wOverviewBlood;
	protected TextWidget m_wOverviewPain;
	protected TextWidget m_wQuickViewAlerts;
	protected Widget m_wInventoryCountBox;
	protected TextWidget m_wInventoryCount;

	protected Widget m_wOvlTourniquetLeftArm;
	protected Widget m_wOvlTourniquetRightArm;
	protected Widget m_wOvlTourniquetLeftLeg;
	protected Widget m_wOvlTourniquetRightLeg;
	protected Widget m_wOvlBoneLeftArm;
	protected Widget m_wOvlBoneRightArm;
	protected Widget m_wOvlBoneLeftLeg;
	protected Widget m_wOvlBoneRightLeg;
	protected Widget m_wOvlIVLeftArm;
	protected Widget m_wOvlIVRightArm;
	protected Widget m_wOvlIVLeftLeg;
	protected Widget m_wOvlIVRightLeg;
	protected Widget m_wOvlIOChest;
	protected Widget m_wOvlChestMarker;

	protected ref array<ref Color> m_aPartColors = {};
	protected string m_sFocusedActionId;
	protected string m_sFocusedButtonId;

	protected ImageWidget m_wTabAccessBg;
	protected ImageWidget m_wTabFluidsBg;
	protected ImageWidget m_wTabIVMedsBg;
	protected ImageWidget m_wTabMedsBg;
	protected ImageWidget m_wTabAEDBg;

	protected ref array<ButtonWidget> m_aActionButtons = {};
	protected ref array<TextWidget> m_aActionLabels = {};
	protected ref array<ImageWidget> m_aActionBgs = {};
	protected ref array<MED82_EMenuActionType> m_aSlotActions = {};

	protected ref array<ButtonWidget> m_aAllButtons = {};
	protected ref array<Widget> m_aFocusOverlays = {};
	protected ref array<string> m_aButtonIds = {};
	protected Widget m_wFocusedButton;
	protected string m_sLastFocusedName;

	static MED82_MedicalMenu OpenForPatient(SCR_ChimeraCharacter target)
	{
		if (!target)
			target = SCR_ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());

		if (!target)
			return null;

		s_PendingTarget = target;
		MenuManager menuMgr = GetGame().GetMenuManager();
		if (!menuMgr)
			return null;

		return MED82_MedicalMenu.Cast(menuMgr.OpenMenu(ChimeraMenuPreset.MED82_MedicalMenu));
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
		{
			inputMgr.AddActionListener("MenuBack", EActionTrigger.DOWN, Close);
			inputMgr.AddActionListener("MenuOpen", EActionTrigger.DOWN, Close);
			inputMgr.AddActionListener("MenuTabLeft", EActionTrigger.DOWN, OnTabLeftPressed);
			inputMgr.AddActionListener("MenuTabRight", EActionTrigger.DOWN, OnTabRightPressed);
		}

		m_SyncComponent = MED82_MonitorSyncComponent.GetLocalInstance();
		if (m_SyncComponent && m_TargetPatient)
		{
			m_SyncComponent.GetOnSnapshotUpdated().Insert(OnSnapshotUpdated);
			m_SyncComponent.SubscribePatient(m_TargetPatient);
		}

		UpdatePatientHeader();
		SelectBodyPart(ECharacterHitZoneGroup.UPPERTORSO);
		RefreshOverview(null);
		if (m_SyncComponent && m_SyncComponent.GetLatestSnapshot())
			RefreshOverview(m_SyncComponent.GetLatestSnapshot());

		SetupNavigation();
		FocusButton(FindButton("BtnPartChest"));
	}

	override void OnMenuFocusGained()
	{
		super.OnMenuFocusGained();
		EnsureValidFocus();
	}

	override void OnMenuClose()
	{
		if (GetGame())
		{
			InputManager inputMgr = GetGame().GetInputManager();
			if (inputMgr)
			{
				inputMgr.RemoveActionListener("MenuBack", EActionTrigger.DOWN, Close);
				inputMgr.RemoveActionListener("MenuOpen", EActionTrigger.DOWN, Close);
				inputMgr.RemoveActionListener("MenuTabLeft", EActionTrigger.DOWN, OnTabLeftPressed);
				inputMgr.RemoveActionListener("MenuTabRight", EActionTrigger.DOWN, OnTabRightPressed);
			}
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
		m_aActionButtons.Clear();
		m_aActionLabels.Clear();
		m_aActionBgs.Clear();
		m_aSlotActions.Clear();
		m_aAllButtons.Clear();
		m_aFocusOverlays.Clear();
		m_aButtonIds.Clear();
		m_wFocusedButton = null;
		m_TargetPatient = null;

		super.OnMenuClose();
	}

	protected void BindWidgets()
	{
		Widget root = GetRootWidget();
		if (!root)
			return;

		m_wPatientName = TextWidget.Cast(root.FindAnyWidget("TxtPatientName"));
		m_wVitalStateBadge = TextWidget.Cast(root.FindAnyWidget("TxtVitalState"));
		m_wVitalStateBg = ImageWidget.Cast(root.FindAnyWidget("ImgVitalStateBg"));

		m_wIndHead = ImageWidget.Cast(root.FindAnyWidget("IndHead"));
		m_wIndChest = ImageWidget.Cast(root.FindAnyWidget("IndChest"));
		m_wIndLeftArm = ImageWidget.Cast(root.FindAnyWidget("IndLeftArm"));
		m_wIndRightArm = ImageWidget.Cast(root.FindAnyWidget("IndRightArm"));
		m_wIndLeftLeg = ImageWidget.Cast(root.FindAnyWidget("IndLeftLeg"));
		m_wIndRightLeg = ImageWidget.Cast(root.FindAnyWidget("IndRightLeg"));

		m_wValHR = TextWidget.Cast(root.FindAnyWidget("ValHR"));
		m_wValBP = TextWidget.Cast(root.FindAnyWidget("ValBP"));
		m_wValSpO2 = TextWidget.Cast(root.FindAnyWidget("ValSpO2"));
		m_wValRR = TextWidget.Cast(root.FindAnyWidget("ValRR"));
		m_wValEtCO2 = TextWidget.Cast(root.FindAnyWidget("ValEtCO2"));
		m_wValRhythm = TextWidget.Cast(root.FindAnyWidget("ValRhythm"));
		m_wValAccessSummary = TextWidget.Cast(root.FindAnyWidget("ValAccessSummary"));
		m_wValFlowRate = TextWidget.Cast(root.FindAnyWidget("ValFlowRate"));
		m_wValAirwayAlerts = TextWidget.Cast(root.FindAnyWidget("ValAirwayAlerts"));
		m_wTreatmentLog = RichTextWidget.Cast(root.FindAnyWidget("TxtTreatmentLog"));

		m_wSelectedPartTitle = TextWidget.Cast(root.FindAnyWidget("TxtSelectedPart"));
		m_wSelectedPartStatus = TextWidget.Cast(root.FindAnyWidget("TxtSelectedPartStatus"));

		m_wOverviewFatal = TextWidget.Cast(root.FindAnyWidget("TxtOverviewFatal"));
		m_wOverviewBleeding = TextWidget.Cast(root.FindAnyWidget("TxtOverviewBleeding"));
		m_wOverviewBlood = TextWidget.Cast(root.FindAnyWidget("TxtOverviewBlood"));
		m_wOverviewPain = TextWidget.Cast(root.FindAnyWidget("TxtOverviewPain"));
		m_wQuickViewAlerts = TextWidget.Cast(root.FindAnyWidget("TxtQuickViewAlerts"));
		m_wInventoryCountBox = root.FindAnyWidget("InventoryCountBox");
		m_wInventoryCount = TextWidget.Cast(root.FindAnyWidget("TxtInventoryCount"));
		if (m_wInventoryCountBox)
			m_wInventoryCountBox.SetVisible(false);

		m_wOvlTourniquetLeftArm = root.FindAnyWidget("OvlTourniquetLeftArm");
		m_wOvlTourniquetRightArm = root.FindAnyWidget("OvlTourniquetRightArm");
		m_wOvlTourniquetLeftLeg = root.FindAnyWidget("OvlTourniquetLeftLeg");
		m_wOvlTourniquetRightLeg = root.FindAnyWidget("OvlTourniquetRightLeg");
		m_wOvlBoneLeftArm = root.FindAnyWidget("OvlBoneLeftArm");
		m_wOvlBoneRightArm = root.FindAnyWidget("OvlBoneRightArm");
		m_wOvlBoneLeftLeg = root.FindAnyWidget("OvlBoneLeftLeg");
		m_wOvlBoneRightLeg = root.FindAnyWidget("OvlBoneRightLeg");
		m_wOvlIVLeftArm = root.FindAnyWidget("OvlIVLeftArm");
		m_wOvlIVRightArm = root.FindAnyWidget("OvlIVRightArm");
		m_wOvlIVLeftLeg = root.FindAnyWidget("OvlIVLeftLeg");
		m_wOvlIVRightLeg = root.FindAnyWidget("OvlIVRightLeg");
		m_wOvlIOChest = root.FindAnyWidget("OvlIOChest");
		m_wOvlChestMarker = root.FindAnyWidget("OvlChestMarker");

		m_aPartColors.Clear();
		for (int p = 0; p < 6; p++)
		{
			m_aPartColors.Insert(Color(0.93, 0.93, 0.95, 1.0));
		}

		m_wTabAccessBg = ImageWidget.Cast(root.FindAnyWidget("BtnTabAccess_Bg"));
		m_wTabFluidsBg = ImageWidget.Cast(root.FindAnyWidget("BtnTabFluids_Bg"));
		m_wTabIVMedsBg = ImageWidget.Cast(root.FindAnyWidget("BtnTabIVMeds_Bg"));
		m_wTabMedsBg = ImageWidget.Cast(root.FindAnyWidget("BtnTabMeds_Bg"));
		m_wTabAEDBg = ImageWidget.Cast(root.FindAnyWidget("BtnTabAED_Bg"));

		m_aActionButtons.Clear();
		m_aActionLabels.Clear();
		m_aActionBgs.Clear();
		m_aSlotActions.Clear();

		for (int i = 1; i <= ACTION_SLOT_COUNT; i++)
		{
			m_aActionButtons.Insert(ButtonWidget.Cast(root.FindAnyWidget(string.Format("BtnAction%1", i))));
			m_aActionLabels.Insert(TextWidget.Cast(root.FindAnyWidget(string.Format("TxtAction%1", i))));
			m_aActionBgs.Insert(ImageWidget.Cast(root.FindAnyWidget(string.Format("BtnAction%1_Bg", i))));
			m_aSlotActions.Insert(MED82_EMenuActionType.CHECK_VITALS);
		}
	}

	protected void BindButtons()
	{
		RegisterButton("BtnPartHead", "PART_HEAD");
		RegisterButton("BtnPartChest", "PART_CHEST");
		RegisterButton("BtnPartLeftArm", "PART_LEFT_ARM");
		RegisterButton("BtnPartRightArm", "PART_RIGHT_ARM");
		RegisterButton("BtnPartLeftLeg", "PART_LEFT_LEG");
		RegisterButton("BtnPartRightLeg", "PART_RIGHT_LEG");

		RegisterButton("BtnTabAccess", "TAB_ACCESS");
		RegisterButton("BtnTabFluids", "TAB_FLUIDS");
		RegisterButton("BtnTabIVMeds", "TAB_IV_MEDS");
		RegisterButton("BtnTabMeds", "TAB_MEDS");
		RegisterButton("BtnTabAED", "TAB_AED");

		for (int i = 1; i <= ACTION_SLOT_COUNT; i++)
		{
			RegisterButton(string.Format("BtnAction%1", i), string.Format("ACT_%1", i));
		}

		RegisterButton("BtnOpenMonitor", "OPEN_MONITOR");
		RegisterButton("BtnClose", "CLOSE");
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

		ButtonWidget button = ButtonWidget.Cast(btn);
		if (button)
		{
			button.ClearFlags(WidgetFlags.NOFOCUS);
			m_aAllButtons.Insert(button);
			m_aFocusOverlays.Insert(root.FindAnyWidget(widgetName + "_Focus"));
			m_aButtonIds.Insert(buttonId);
		}
		m_aButtonHandlers.Insert(handler);
	}

	protected void OnButtonClicked(string buttonId)
	{
		if (buttonId == "CLOSE")
		{
			Close();
			return;
		}

		if (buttonId == "OPEN_MONITOR")
		{
			MED82_PatientMonitorMenu.OpenForPatient(m_TargetPatient);
			return;
		}

		if (buttonId == "PART_HEAD")
		{
			SelectBodyPart(ECharacterHitZoneGroup.HEAD);
			return;
		}
		if (buttonId == "PART_CHEST")
		{
			SelectBodyPart(ECharacterHitZoneGroup.UPPERTORSO);
			return;
		}
		if (buttonId == "PART_LEFT_ARM")
		{
			SelectBodyPart(ECharacterHitZoneGroup.LEFTARM);
			return;
		}
		if (buttonId == "PART_RIGHT_ARM")
		{
			SelectBodyPart(ECharacterHitZoneGroup.RIGHTARM);
			return;
		}
		if (buttonId == "PART_LEFT_LEG")
		{
			SelectBodyPart(ECharacterHitZoneGroup.LEFTLEG);
			return;
		}
		if (buttonId == "PART_RIGHT_LEG")
		{
			SelectBodyPart(ECharacterHitZoneGroup.RIGHTLEG);
			return;
		}

		if (buttonId == "TAB_ACCESS")
		{
			SelectTab(MED82_EMenuTab.ACCESS);
			return;
		}
		if (buttonId == "TAB_FLUIDS")
		{
			SelectTab(MED82_EMenuTab.FLUIDS);
			return;
		}
		if (buttonId == "TAB_IV_MEDS")
		{
			SelectTab(MED82_EMenuTab.IV_MEDS);
			return;
		}
		if (buttonId == "TAB_MEDS")
		{
			SelectTab(MED82_EMenuTab.MEDS);
			return;
		}
		if (buttonId == "TAB_AED")
		{
			SelectTab(MED82_EMenuTab.AED);
			return;
		}

		if (!m_SyncComponent || !m_TargetPatient)
			return;

		for (int i = 0; i < ACTION_SLOT_COUNT; i++)
		{
			if (buttonId == string.Format("ACT_%1", i + 1))
			{
				m_SyncComponent.RequestMenuAction(m_TargetPatient, m_aSlotActions[i], m_eSelectedGroup);
				return;
			}
		}
	}

	protected void SelectTab(MED82_EMenuTab tab)
	{
		m_eActiveTab = tab;

		MED82_MonitorSnapshot snap = null;
		if (m_SyncComponent)
			snap = m_SyncComponent.GetLatestSnapshot();

		RefreshRightPanel(snap);
	}

	protected void UpdatePatientHeader()
	{
		if (!m_wPatientName || !m_TargetPatient)
			return;

		string patientName = "Casualty";
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
		{
			int playerId = playerMgr.GetPlayerIdFromControlledEntity(m_TargetPatient);
			if (playerId > 0)
				patientName = playerMgr.GetPlayerName(playerId);
		}

		m_wPatientName.SetText(patientName);
	}

	protected void SelectBodyPart(ECharacterHitZoneGroup group)
	{
		m_eSelectedGroup = group;

		MED82_MonitorSnapshot snap = null;
		if (m_SyncComponent)
			snap = m_SyncComponent.GetLatestSnapshot();

		RefreshRightPanel(snap);
		RefreshSilhouetteIndicators(snap);
	}

	protected void OnSnapshotUpdated(MED82_MonitorSnapshot snap)
	{
		if (!snap)
			return;

		RefreshVitalsPanel(snap);
		RefreshSilhouetteIndicators(snap);
		RefreshRightPanel(snap);
		RefreshOverview(snap);
	}

	protected void RefreshVitalsPanel(notnull MED82_MonitorSnapshot snap)
	{
		if (m_wVitalStateBadge)
			m_wVitalStateBadge.SetText(MED82_MonitorSnapshot.GetVitalStateLabel(snap.m_eVitalState));

		if (m_wVitalStateBg)
		{
			switch (snap.m_eVitalState)
			{
				case ACE_Medical_EVitalStateID.STABLE:
					m_wVitalStateBg.SetColor(Color(0.12, 0.55, 0.25, 1.0));
					break;
				case ACE_Medical_EVitalStateID.UNSTABLE:
					m_wVitalStateBg.SetColor(Color(0.75, 0.52, 0.10, 1.0));
					break;
				case ACE_Medical_EVitalStateID.CRITICAL:
				case ACE_Medical_EVitalStateID.RESUSCITATION:
					m_wVitalStateBg.SetColor(Color(0.80, 0.28, 0.10, 1.0));
					break;
				default:
					m_wVitalStateBg.SetColor(Color(0.78, 0.10, 0.14, 1.0));
					break;
			}
		}

		if (m_wValHR)
			m_wValHR.SetText(string.Format("%1 BPM", Math.Round(snap.m_fHeartRate)));

		if (m_wValBP)
			m_wValBP.SetText(string.Format("%1/%2 mmHg", Math.Round(snap.m_fSystolicBP), Math.Round(snap.m_fDiastolicBP)));

		if (m_wValSpO2)
			m_wValSpO2.SetText(string.Format("%1%%", Math.Round(snap.m_fSpO2)));

		if (m_wValRR)
			m_wValRR.SetText(string.Format("%1 /min", Math.Round(snap.m_fRespiratoryRate)));

		if (m_wValEtCO2)
			m_wValEtCO2.SetText(string.Format("%1 mmHg", Math.Round(snap.m_fEtCO2)));

		if (m_wValRhythm)
			m_wValRhythm.SetText(MED82_MonitorSnapshot.GetRhythmLabel(snap.m_iCardiacRhythm));

		if (m_wValAccessSummary)
		{
			int iv20Count = 0;
			int iv16Count = 0;
			int ioCount = 0;
			for (int i = 0; i < MED82_EAccessSite.COUNT; i++)
			{
				MED82_EAccessType accessType = snap.GetAccessAtSite(i);
				if (accessType == MED82_EAccessType.IV_20G)
					iv20Count++;
				else if (accessType == MED82_EAccessType.IV_16G)
					iv16Count++;
				else if (accessType == MED82_EAccessType.IO_FAST1)
					ioCount++;
			}

			int ivTotal = iv20Count + iv16Count;
			if (ivTotal == 0 && ioCount == 0)
				m_wValAccessSummary.SetText("None");
			else
				m_wValAccessSummary.SetText(string.Format("%1x 16G, %2x 20G, %3x IO", iv16Count, iv20Count, ioCount));
		}

		if (m_wValFlowRate)
		{
			int multTenths = Math.Round(snap.m_fFlowRateMultiplier * 10.0);
			int multWhole = multTenths / 10;
			int multFrac = multTenths % 10;
			int mlPerMin = Math.Round(snap.m_fFlowRateMLPerMin);

			string flowText = string.Format("%1.%2x (%3 mL/min)", multWhole, multFrac, mlPerMin);
			if (snap.m_fActiveInfusionML > 0.5)
				flowText = string.Format("%1 | %2 mL left", flowText, Math.Round(snap.m_fActiveInfusionML));
			if (snap.IsIVPausedInArrest())
				flowText = flowText + " [IV PAUSED]";

			m_wValFlowRate.SetText(flowText);
		}

		if (m_wValAirwayAlerts)
		{
			array<string> alerts = {};
			if (snap.HasTensionPneumothorax())
				alerts.Insert("TENSION PNEUMO");
			if (snap.IsCPRPerformed())
				alerts.Insert("CPR IN PROGRESS");

			if (alerts.IsEmpty())
				m_wValAirwayAlerts.SetText("Chest Clear");
			else
				m_wValAirwayAlerts.SetText(SCR_StringHelper.Join(" | ", alerts));
		}

		if (m_wTreatmentLog)
		{
			string logText = BuildTreatmentLogText();
			if (logText.IsEmpty())
				m_wTreatmentLog.SetText("No recent treatments recorded.");
			else
				m_wTreatmentLog.SetText(logText);
		}
	}

	protected string BuildTreatmentLogText()
	{
		if (!m_TargetPatient)
			return string.Empty;

		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(m_TargetPatient.FindComponent(ACE_Medical_MedicationComponent));
		if (!medComp)
			return string.Empty;

		array<float> times;
		array<string> messages;
		array<string> authors;
		medComp.GetLogData(times, messages, authors);
		if (!times || !messages || messages.IsEmpty())
			return string.Empty;

		array<string> lines = {};
		for (int i = messages.Count() - 1; i >= 0; i--)
		{
			string message = WidgetManager.Translate(messages[i]);
			string author = "N/A";
			if (authors && i < authors.Count() && !authors[i].IsEmpty())
				author = authors[i];

			if (i >= times.Count())
			{
				lines.Insert(string.Format("%1 (%2)", message, author));
				continue;
			}

			int hours = Math.Floor(times[i]);
			int minutes = Math.Round(60 * (times[i] - hours));
			if (minutes >= 60)
			{
				minutes = 0;
				hours++;
			}

			string hourText = hours.ToString();
			if (hours < 10)
				hourText = "0" + hourText;

			string minuteText = minutes.ToString();
			if (minutes < 10)
				minuteText = "0" + minuteText;

			lines.Insert(string.Format("%1:%2 %3 (%4)", hourText, minuteText, message, author));
		}

		return SCR_StringHelper.Join("\n", lines);
	}

	protected void RefreshSilhouetteIndicators(MED82_MonitorSnapshot snap)
	{
		if (m_aPartColors.Count() < 6)
			return;

		MED82_SurgeryComponent surgery = GetSurgeryComponent();

		bool headBleeding = snap && snap.IsRegionBleeding(MED82_EBleedingBit.HEAD);
		bool headDamaged = snap && snap.IsRegionDamaged(MED82_EBleedingBit.HEAD);
		m_aPartColors[0] = GetRegionColor(headBleeding, headDamaged, false, false);

		bool chestBleeding = snap && (snap.IsRegionBleeding(MED82_EBleedingBit.CHEST) || snap.HasTensionPneumothorax());
		bool chestIO = snap && snap.GetAccessAtSite(MED82_EAccessSite.STERNUM) == MED82_EAccessType.IO_FAST1;
		bool severe = surgery && surgery.HasSevereInjury();
		bool chestDamaged = severe || (snap && snap.IsRegionDamaged(MED82_EBleedingBit.CHEST));
		bool chestTreated = snap && snap.AreAEDPadsAttached() && !severe;
		m_aPartColors[1] = GetRegionColor(chestBleeding, chestDamaged, chestIO, chestTreated);

		m_aPartColors[2] = GetLimbColor(snap, surgery, ECharacterHitZoneGroup.LEFTARM, MED82_EBleedingBit.LEFT_ARM, MED82_ETourniquetBit.LEFT_ARM, MED82_EAccessSite.LEFT_ARM);
		m_aPartColors[3] = GetLimbColor(snap, surgery, ECharacterHitZoneGroup.RIGHTARM, MED82_EBleedingBit.RIGHT_ARM, MED82_ETourniquetBit.RIGHT_ARM, MED82_EAccessSite.RIGHT_ARM);
		m_aPartColors[4] = GetLimbColor(snap, surgery, ECharacterHitZoneGroup.LEFTLEG, MED82_EBleedingBit.LEFT_LEG, MED82_ETourniquetBit.LEFT_LEG, MED82_EAccessSite.LEFT_LEG);
		m_aPartColors[5] = GetLimbColor(snap, surgery, ECharacterHitZoneGroup.RIGHTLEG, MED82_EBleedingBit.RIGHT_LEG, MED82_ETourniquetBit.RIGHT_LEG, MED82_EAccessSite.RIGHT_LEG);

		RepaintBodyParts();
		RefreshPartOutlines();
		RefreshOverlays(snap, surgery);
	}

	protected Color GetLimbColor(MED82_MonitorSnapshot snap, MED82_SurgeryComponent surgery, ECharacterHitZoneGroup group, MED82_EBleedingBit bleedBit, MED82_ETourniquetBit tqBit, MED82_EAccessSite site)
	{
		bool bleeding = snap && snap.IsRegionBleeding(bleedBit);
		bool tourniquet = snap && snap.IsTourniquetted(tqBit);
		bool access = snap && snap.GetAccessAtSite(site) != MED82_EAccessType.NONE;
		bool broken = surgery && surgery.HasBrokenBoneOnLimb(group);
		bool damaged = snap && snap.IsRegionDamaged(bleedBit);
		return GetRegionColor(bleeding, tourniquet || broken || damaged, access, false);
	}

	protected Color GetRegionColor(bool bleeding, bool moderate, bool hasAccess, bool treated)
	{
		if (bleeding)
			return Color(0.90, 0.24, 0.22, 1.0);
		if (moderate)
			return Color(0.88, 0.80, 0.45, 1.0);
		if (hasAccess)
			return Color(0.35, 0.82, 0.95, 1.0);
		if (treated)
			return Color(0.68, 0.72, 0.96, 1.0);

		return Color(0.93, 0.93, 0.95, 1.0);
	}

	protected void RepaintBodyParts()
	{
		if (m_aPartColors.Count() < 6)
			return;

		PaintBodyPart(m_wIndHead, 0, ECharacterHitZoneGroup.HEAD);
		PaintBodyPart(m_wIndChest, 1, ECharacterHitZoneGroup.UPPERTORSO);
		PaintBodyPart(m_wIndLeftArm, 2, ECharacterHitZoneGroup.LEFTARM);
		PaintBodyPart(m_wIndRightArm, 3, ECharacterHitZoneGroup.RIGHTARM);
		PaintBodyPart(m_wIndLeftLeg, 4, ECharacterHitZoneGroup.LEFTLEG);
		PaintBodyPart(m_wIndRightLeg, 5, ECharacterHitZoneGroup.RIGHTLEG);
	}

	protected void PaintBodyPart(ImageWidget widget, int index, ECharacterHitZoneGroup group)
	{
		if (!widget)
			return;

		Color col = null;
		if (index >= 0 && index < m_aPartColors.Count())
			col = m_aPartColors[index];

		if (!col)
			col = Color(0.93, 0.93, 0.95, 1.0);

		widget.SetColor(col);
	}

	protected string GetPartButtonName(ECharacterHitZoneGroup group)
	{
		switch (group)
		{
			case ECharacterHitZoneGroup.HEAD:
				return "BtnPartHead";
			case ECharacterHitZoneGroup.LEFTARM:
				return "BtnPartLeftArm";
			case ECharacterHitZoneGroup.RIGHTARM:
				return "BtnPartRightArm";
			case ECharacterHitZoneGroup.LEFTLEG:
				return "BtnPartLeftLeg";
			case ECharacterHitZoneGroup.RIGHTLEG:
				return "BtnPartRightLeg";
		}

		return "BtnPartChest";
	}

	protected void SetPartOutlineVisible(string buttonName, bool show)
	{
		Widget root = GetRootWidget();
		if (!root)
			return;

		Widget border = root.FindAnyWidget(buttonName + "_FocusBorder");
		if (!border)
			return;

		if (show)
			border.SetOpacity(1);
		else
			border.SetOpacity(0);
	}

	protected string GetPartButtonNameById(string buttonId)
	{
		int idx = m_aButtonIds.Find(buttonId);
		if (idx < 0 || idx >= m_aAllButtons.Count() || !m_aAllButtons[idx])
			return string.Empty;

		return m_aAllButtons[idx].GetName();
	}

	protected void RefreshPartOutlines()
	{
		array<string> parts = {"BtnPartHead", "BtnPartChest", "BtnPartLeftArm", "BtnPartRightArm", "BtnPartLeftLeg", "BtnPartRightLeg"};
		string selectedName = GetPartButtonName(m_eSelectedGroup);
		string focusedName = string.Empty;
		if (m_sFocusedButtonId.IndexOf("PART_") == 0)
			focusedName = GetPartButtonNameById(m_sFocusedButtonId);

		foreach (string partName : parts)
		{
			SetPartOutlineVisible(partName, partName == selectedName || partName == focusedName);
		}
	}

	protected MED82_SurgeryComponent GetSurgeryComponent()
	{
		if (!m_TargetPatient)
			return null;

		return MED82_SurgeryComponent.Cast(m_TargetPatient.FindComponent(MED82_SurgeryComponent));
	}

	protected void SetMarkerVisible(Widget marker, bool show)
	{
		if (!marker)
			return;

		if (show)
			marker.SetOpacity(1);
		else
			marker.SetOpacity(0);
	}

	protected bool HasLimbIV(MED82_MonitorSnapshot snap, MED82_EAccessSite site)
	{
		if (!snap)
			return false;

		MED82_EAccessType access = snap.GetAccessAtSite(site);
		return access == MED82_EAccessType.IV_16G || access == MED82_EAccessType.IV_20G;
	}

	protected void RefreshOverlays(MED82_MonitorSnapshot snap, MED82_SurgeryComponent surgery)
	{
		SetMarkerVisible(m_wOvlTourniquetLeftArm, snap && snap.IsTourniquetted(MED82_ETourniquetBit.LEFT_ARM));
		SetMarkerVisible(m_wOvlTourniquetRightArm, snap && snap.IsTourniquetted(MED82_ETourniquetBit.RIGHT_ARM));
		SetMarkerVisible(m_wOvlTourniquetLeftLeg, snap && snap.IsTourniquetted(MED82_ETourniquetBit.LEFT_LEG));
		SetMarkerVisible(m_wOvlTourniquetRightLeg, snap && snap.IsTourniquetted(MED82_ETourniquetBit.RIGHT_LEG));

		SetMarkerVisible(m_wOvlBoneLeftArm, surgery && surgery.HasBrokenBoneOnLimb(ECharacterHitZoneGroup.LEFTARM));
		SetMarkerVisible(m_wOvlBoneRightArm, surgery && surgery.HasBrokenBoneOnLimb(ECharacterHitZoneGroup.RIGHTARM));
		SetMarkerVisible(m_wOvlBoneLeftLeg, surgery && surgery.HasBrokenBoneOnLimb(ECharacterHitZoneGroup.LEFTLEG));
		SetMarkerVisible(m_wOvlBoneRightLeg, surgery && surgery.HasBrokenBoneOnLimb(ECharacterHitZoneGroup.RIGHTLEG));

		SetMarkerVisible(m_wOvlIVLeftArm, HasLimbIV(snap, MED82_EAccessSite.LEFT_ARM));
		SetMarkerVisible(m_wOvlIVRightArm, HasLimbIV(snap, MED82_EAccessSite.RIGHT_ARM));
		SetMarkerVisible(m_wOvlIVLeftLeg, HasLimbIV(snap, MED82_EAccessSite.LEFT_LEG));
		SetMarkerVisible(m_wOvlIVRightLeg, HasLimbIV(snap, MED82_EAccessSite.RIGHT_LEG));

		bool chestIO = snap && snap.GetAccessAtSite(MED82_EAccessSite.STERNUM) == MED82_EAccessType.IO_FAST1;
		SetMarkerVisible(m_wOvlIOChest, chestIO);
		SetMarkerVisible(m_wOvlChestMarker, snap && snap.HasTensionPneumothorax());
	}

	protected void RefreshTabHighlights()
	{
		Color activeCol = Color(0.78, 0.55, 0.14, 1.0);
		Color inactiveCol = Color(0.14, 0.15, 0.17, 0.9);
		Color activeTxtCol = Color(0.06, 0.06, 0.07, 1.0);
		Color inactiveTxtCol = Color(0.95, 0.95, 0.96, 1.0);

		if (m_wTabAccessBg)
			m_wTabAccessBg.SetColor(GetTabColor(MED82_EMenuTab.ACCESS, activeCol, inactiveCol));
		if (m_wTabFluidsBg)
			m_wTabFluidsBg.SetColor(GetTabColor(MED82_EMenuTab.FLUIDS, activeCol, inactiveCol));
		if (m_wTabIVMedsBg)
			m_wTabIVMedsBg.SetColor(GetTabColor(MED82_EMenuTab.IV_MEDS, activeCol, inactiveCol));
		if (m_wTabMedsBg)
			m_wTabMedsBg.SetColor(GetTabColor(MED82_EMenuTab.MEDS, activeCol, inactiveCol));
		if (m_wTabAEDBg)
			m_wTabAEDBg.SetColor(GetTabColor(MED82_EMenuTab.AED, activeCol, inactiveCol));

		Widget root = GetRootWidget();
		if (!root)
			return;

		SetTabLabelColor(root, "BtnTabAccess_Txt", MED82_EMenuTab.ACCESS, activeTxtCol, inactiveTxtCol);
		SetTabLabelColor(root, "BtnTabFluids_Txt", MED82_EMenuTab.FLUIDS, activeTxtCol, inactiveTxtCol);
		SetTabLabelColor(root, "BtnTabIVMeds_Txt", MED82_EMenuTab.IV_MEDS, activeTxtCol, inactiveTxtCol);
		SetTabLabelColor(root, "BtnTabMeds_Txt", MED82_EMenuTab.MEDS, activeTxtCol, inactiveTxtCol);
		SetTabLabelColor(root, "BtnTabAED_Txt", MED82_EMenuTab.AED, activeTxtCol, inactiveTxtCol);
	}

	protected void SetTabLabelColor(notnull Widget root, string widgetName, MED82_EMenuTab tab, Color activeCol, Color inactiveCol)
	{
		TextWidget label = TextWidget.Cast(root.FindAnyWidget(widgetName));
		if (!label)
			return;

		label.SetColor(GetTabColor(tab, activeCol, inactiveCol));
	}

	protected Color GetTabColor(MED82_EMenuTab tab, Color activeCol, Color inactiveCol)
	{
		if (m_eActiveTab == tab)
			return activeCol;
		return inactiveCol;
	}

	protected void ClearActionSlots()
	{
		for (int i = 0; i < ACTION_SLOT_COUNT; i++)
		{
			SetActionSlot(i, "", MED82_EMenuActionType.CHECK_VITALS, false);
		}
	}

	protected void SetActionSlot(int index, string text, MED82_EMenuActionType actionType, bool enabled, bool isAlert = false)
	{
		if (index < 0 || index >= m_aActionButtons.Count())
			return;

		ButtonWidget btn = m_aActionButtons[index];
		TextWidget label = m_aActionLabels[index];
		ImageWidget bg = m_aActionBgs[index];
		m_aSlotActions[index] = actionType;

		bool visible = !text.IsEmpty();
		if (btn)
		{
			btn.SetVisible(visible);
			btn.SetEnabled(visible && enabled);
		}

		if (label && visible)
			label.SetText(text);

		if (bg && visible)
		{
			if (!enabled)
				bg.SetColor(Color(0.03, 0.03, 0.04, 0.55));
			else if (isAlert)
				bg.SetColor(Color(0.32, 0.06, 0.06, 0.92));
			else
				bg.SetColor(Color(0.03, 0.03, 0.04, 0.92));

			if (label)
			{
				if (enabled)
					label.SetColor(Color(0.96, 0.97, 0.98, 1.0));
				else
					label.SetColor(Color(0.55, 0.56, 0.58, 1.0));
			}
		}
	}

	protected string FormatItemLabel(string name, int count, bool needsAccess, bool hasAccess)
	{
		if (needsAccess && !hasAccess)
			return string.Format("%1 (%2) [Need IV/IO]", name, count);

		return string.Format("%1 (%2)", name, count);
	}

	protected void RefreshOverview(MED82_MonitorSnapshot snap)
	{
		MED82_SurgeryComponent surgery = GetSurgeryComponent();

		int bloodPct = -1;
		int painPct = -1;
		if (snap)
		{
			bloodPct = snap.m_iBloodVolumePct;
			painPct = snap.m_iPainPct;
		}

		bool fatal = bloodPct >= 0 && bloodPct <= 30;
		if (m_wOverviewFatal)
		{
			if (fatal)
				m_wOverviewFatal.SetText("Lost a fatal amount of blood");
			else
				m_wOverviewFatal.SetText("");
		}

		int bleedingRegions = 0;
		if (snap)
		{
			if (snap.IsRegionBleeding(MED82_EBleedingBit.HEAD)) bleedingRegions++;
			if (snap.IsRegionBleeding(MED82_EBleedingBit.CHEST)) bleedingRegions++;
			if (snap.IsRegionBleeding(MED82_EBleedingBit.LEFT_ARM)) bleedingRegions++;
			if (snap.IsRegionBleeding(MED82_EBleedingBit.RIGHT_ARM)) bleedingRegions++;
			if (snap.IsRegionBleeding(MED82_EBleedingBit.LEFT_LEG)) bleedingRegions++;
			if (snap.IsRegionBleeding(MED82_EBleedingBit.RIGHT_LEG)) bleedingRegions++;
		}

		if (m_wOverviewBleeding)
		{
			if (snap && snap.m_bOutOfRange)
				m_wOverviewBleeding.SetText("Patient out of range (over 10 m) - live sync stopped");
			else if (!snap)
				m_wOverviewBleeding.SetText("Syncing live vitals...");
			else if (bleedingRegions == 0)
				m_wOverviewBleeding.SetText("No active bleeding");
			else if (bleedingRegions == 1)
				m_wOverviewBleeding.SetText("Bleeding: 1 body region");
			else
				m_wOverviewBleeding.SetText(string.Format("Bleeding: %1 body regions", bleedingRegions));
		}

		if (m_wOverviewBlood)
		{
			if (bloodPct < 0)
				m_wOverviewBlood.SetText("Blood Volume: --%");
			else
				m_wOverviewBlood.SetText(string.Format("Blood Volume: %1%%", bloodPct));

			if (bloodPct >= 0 && bloodPct <= 50)
				m_wOverviewBlood.SetColor(Color(0.95, 0.45, 0.15, 1.0));
			else
				m_wOverviewBlood.SetColor(Color(0.95, 0.72, 0.22, 1.0));
		}

		if (m_wOverviewPain)
		{
			if (painPct < 0)
				m_wOverviewPain.SetText("Pain: --");
			else if (painPct < 10)
				m_wOverviewPain.SetText("Pain: None");
			else if (painPct < 40)
				m_wOverviewPain.SetText(string.Format("Pain: Mild (%1%%)", painPct));
			else if (painPct < 70)
				m_wOverviewPain.SetText(string.Format("Pain: Moderate (%1%%)", painPct));
			else
				m_wOverviewPain.SetText(string.Format("Pain: Severe (%1%%)", painPct));
		}

		if (m_wQuickViewAlerts)
		{
			array<string> alerts = {};
			if (surgery)
			{
				if (surgery.HasSevereInjury())
					alerts.Insert("SEVERE INJURY");
				if (surgery.HasAnyBrokenBone())
					alerts.Insert("FRACTURE");
			}
			if (snap && snap.HasTensionPneumothorax())
				alerts.Insert("TENSION PNEUMO");

			string alertText = SCR_StringHelper.Join(" | ", alerts);
			m_wQuickViewAlerts.SetText(alertText);
		}
	}

	protected void UpdateInventoryCount(string buttonId)
	{
		if (!m_wInventoryCount)
			return;

		int slot = -1;
		for (int i = 0; i < ACTION_SLOT_COUNT; i++)
		{
			if (buttonId == string.Format("ACT_%1", i + 1))
				slot = i;
		}

		if (slot < 0 || slot >= m_aSlotActions.Count() || slot >= m_aActionButtons.Count() || !m_aActionButtons[slot] || !m_aActionButtons[slot].IsVisible())
		{
			if (m_wInventoryCountBox)
				m_wInventoryCountBox.SetVisible(false);
			m_wInventoryCount.SetText("");
			return;
		}

		int count = GetActionInventoryCount(m_aSlotActions[slot]);
		if (count < 0)
		{
			if (m_wInventoryCountBox)
				m_wInventoryCountBox.SetVisible(false);
			m_wInventoryCount.SetText("");
			return;
		}

		if (m_wInventoryCountBox)
			m_wInventoryCountBox.SetVisible(true);
		m_wInventoryCount.SetText(string.Format("%1 in your inventory", count));
	}

	protected int CountAEDInInventory(IEntity medic)
	{
		SCR_InventoryStorageManagerComponent invMgr = SCR_InventoryStorageManagerComponent.Cast(medic.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!invMgr)
			return 0;

		array<IEntity> matches = {};
		invMgr.FindItems(matches, new MED82_AEDItemPredicate());
		return matches.Count();
	}

	protected int GetActionInventoryCount(MED82_EMenuActionType actionType)
	{
		IEntity medic = SCR_PlayerController.GetLocalControlledEntity();
		if (!medic)
			return -1;

		switch (actionType)
		{
			case MED82_EMenuActionType.ESTABLISH_IV_16G:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_IV_16G);
			case MED82_EMenuActionType.ESTABLISH_IV_20G:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_IV_20G);
			case MED82_EMenuActionType.ESTABLISH_IO:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_IO_FAST1);
			case MED82_EMenuActionType.ADMIN_BLOOD_BAG:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_BLOOD_BAG);
			case MED82_EMenuActionType.ADMIN_PLASMA_BAG:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_PLASMA_BAG);
			case MED82_EMenuActionType.ADMIN_SALINE_BAG:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.SALINE);
			case MED82_EMenuActionType.ADMIN_FENTANYL:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_FENTANYL);
			case MED82_EMenuActionType.ADMIN_TXA:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_TXA);
			case MED82_EMenuActionType.ADMIN_AMIODARONE:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_AMIODARONE);
			case MED82_EMenuActionType.ADMIN_LIDOCAINE:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_LIDOCAINE);
			case MED82_EMenuActionType.ADMIN_ONDANSETRON:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_ONDANSETRON);
			case MED82_EMenuActionType.ADMIN_NOREPINEPHRINE:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_NOREPINEPHRINE);
			case MED82_EMenuActionType.ADMIN_MORPHINE:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MORPHINE);
			case MED82_EMenuActionType.ADMIN_EPINEPHRINE:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.ACE_MEDICAL_EPINEPHRINE_INJECTOR, true, SCR_EConsumableType.ACE_MEDICAL_EPINEPHRINE);
			case MED82_EMenuActionType.ADMIN_PHENYLEPHRINE:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.ACE_MEDICAL_PHENYLEPHRINE_INJECTOR);
			case MED82_EMenuActionType.ADMIN_METOPROLOL:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.ACE_MEDICAL_METOPROLOL_INJECTOR);
			case MED82_EMenuActionType.ADMIN_ATROPINE:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_ATROPINE_AUTOINJECTOR);
			case MED82_EMenuActionType.ADMIN_NALOXONE:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_NALOXONE_NASAL_SPRAY, true, SCR_EConsumableType.ACE_MEDICAL_NALOXONE_INJECTOR);
			case MED82_EMenuActionType.ADMIN_AMMONIUM_CARBONATE:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.ACE_MEDICAL_AMMONIUM_CARBONATE);
			case MED82_EMenuActionType.AED_ATTACH_PADS:
				return CountAEDInInventory(medic);
			case MED82_EMenuActionType.BANDAGE:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.BANDAGE);
			case MED82_EMenuActionType.TOURNIQUET_APPLY:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.TOURNIQUET);
			case MED82_EMenuActionType.SUTURE_SEVERE:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_SURGICAL_KIT);
			case MED82_EMenuActionType.CHEST_SEAL:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.ACE_MEDICAL_CHEST_SEAL);
			case MED82_EMenuActionType.NCD:
				return MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.ACE_MEDICAL_NCD_KIT);
		}

		return -1;
	}

	protected void RefreshRightPanel(MED82_MonitorSnapshot snap)
	{
		RefreshOverview(snap);
		string partTitle = GetBodyPartTitle(m_eSelectedGroup);
		if (m_wSelectedPartTitle)
			m_wSelectedPartTitle.SetText(partTitle);

		if (m_wSelectedPartStatus)
			m_wSelectedPartStatus.SetText(BuildBodyPartStatus(m_eSelectedGroup, snap));

		RefreshTabHighlights();
		ClearActionSlots();
		RefreshPartOutlines();

		IEntity localMedic = SCR_PlayerController.GetLocalControlledEntity();
		bool hasAnyAccess = snap && snap.HasAnyAccess();

		switch (m_eActiveTab)
		{
			case MED82_EMenuTab.ACCESS:
			{
				PopulateAccessTab(snap, localMedic);
				SetActionSlot(PINNED_VITALS_SLOT, "Check Vitals / Pulse", MED82_EMenuActionType.CHECK_VITALS, true);
				break;
			}
			case MED82_EMenuTab.FLUIDS:
			{
				PopulateFluidsTab(localMedic, hasAnyAccess);
				break;
			}
			case MED82_EMenuTab.IV_MEDS:
			{
				PopulateIVMedsTab(localMedic, hasAnyAccess);
				break;
			}
			case MED82_EMenuTab.MEDS:
			{
				PopulateMedsTab(localMedic);
				break;
			}
			case MED82_EMenuTab.AED:
			{
				PopulateAEDTab(snap, localMedic);
				break;
			}
		}

		UpdateActionNavigation();
		EnsureValidFocus();
		UpdateInventoryCount(m_sFocusedActionId);
	}

	protected bool IsLimbSelected()
	{
		return m_eSelectedGroup == ECharacterHitZoneGroup.LEFTARM || m_eSelectedGroup == ECharacterHitZoneGroup.RIGHTARM
			|| m_eSelectedGroup == ECharacterHitZoneGroup.LEFTLEG || m_eSelectedGroup == ECharacterHitZoneGroup.RIGHTLEG;
	}

	protected void SetCountedSlot(int index, string name, int count, MED82_EMenuActionType actionType, bool enabled, bool isAlert = false)
	{
		SetActionSlot(index, string.Format("%1 (%2)", name, count), actionType, enabled && count > 0, isAlert);
	}

	protected void AppendTreatmentSlots(int startSlot, MED82_MonitorSnapshot snap, IEntity medic)
	{
		int slot = startSlot;
		MED82_EBleedingBit regionBit = MED82_MonitorSnapshot.GroupToRegionBit(m_eSelectedGroup);
		MED82_SurgeryComponent surgery = GetSurgeryComponent();

		int bandageCount = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.BANDAGE);
		bool bleeding = snap && snap.IsRegionBleeding(regionBit);
		SetCountedSlot(slot, "Bandage", bandageCount, MED82_EMenuActionType.BANDAGE, bleeding, bleeding);
		slot++;

		if (IsLimbSelected())
		{
			if (IsSelectedLimbTourniquetted(m_eSelectedGroup, snap))
			{
				SetActionSlot(slot, "Remove Tourniquet", MED82_EMenuActionType.TOURNIQUET_REMOVE, true, true);
			}
			else
			{
				int tqCount = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.TOURNIQUET);
				SetCountedSlot(slot, "Apply Tourniquet", tqCount, MED82_EMenuActionType.TOURNIQUET_APPLY, true);
			}
			slot++;

			if (surgery && surgery.HasBrokenBoneOnLimb(m_eSelectedGroup))
			{
				SetActionSlot(slot, "Reset Broken Bone", MED82_EMenuActionType.RESET_BROKEN_BONE, true);
				slot++;
			}
		}

		if (m_eSelectedGroup == ECharacterHitZoneGroup.UPPERTORSO)
		{
			int sealCount = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.ACE_MEDICAL_CHEST_SEAL);
			SetCountedSlot(slot, "Apply Chest Seal", sealCount, MED82_EMenuActionType.CHEST_SEAL, true);
			slot++;

			int ncdCount = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.ACE_MEDICAL_NCD_KIT);
			bool tension = snap && snap.HasTensionPneumothorax();
			SetCountedSlot(slot, "Needle Chest Decompression", ncdCount, MED82_EMenuActionType.NCD, tension, tension);
			slot++;

			if (surgery && surgery.HasSevereInjury())
			{
				int kitCount = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_SURGICAL_KIT);
				SetCountedSlot(slot, "Suture Severe Injury", kitCount, MED82_EMenuActionType.SUTURE_SEVERE, true, true);
				slot++;
			}
		}
	}

	protected void PopulateAccessTab(MED82_MonitorSnapshot snap, IEntity medic)
	{
		if (m_eSelectedGroup == ECharacterHitZoneGroup.HEAD)
		{
			AppendTreatmentSlots(0, snap, medic);
			return;
		}

		if (m_eSelectedGroup == ECharacterHitZoneGroup.UPPERTORSO)
		{
			bool hasIO = snap && (snap.GetAccessAtSite(MED82_EAccessSite.STERNUM) == MED82_EAccessType.IO_FAST1);
			if (hasIO)
			{
				AppendTreatmentSlots(0, snap, medic);
				return;
			}

			int ioCount = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_IO_FAST1);
			SetActionSlot(0, string.Format("Establish 45mm Sternal IO (%1)", ioCount), MED82_EMenuActionType.ESTABLISH_IO, ioCount > 0);

			AppendTreatmentSlots(1, snap, medic);
			return;
		}

		MED82_EAccessSite site = MED82_AccessComponent.HitZoneGroupToAccessSite(m_eSelectedGroup);
		MED82_EAccessType limbAccess = MED82_EAccessType.NONE;
		if (snap)
			limbAccess = snap.GetAccessAtSite(site);

		bool limbTQ = IsSelectedLimbTourniquetted(m_eSelectedGroup, snap);

		if (limbAccess == MED82_EAccessType.IV_16G)
		{
			AppendTreatmentSlots(0, snap, medic);
		}
		else if (limbAccess == MED82_EAccessType.IV_20G)
		{
			if (!limbTQ)
			{
				int iv16Count = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_IV_16G);
				SetActionSlot(0, string.Format("Upgrade to 16G IV (%1)", iv16Count), MED82_EMenuActionType.ESTABLISH_IV_16G, iv16Count > 0);
			}
			else
			{
				SetActionSlot(0, "IV Blocked (Tourniquet Applied)", MED82_EMenuActionType.CHECK_VITALS, false);
			}

			AppendTreatmentSlots(1, snap, medic);
		}
		else if (limbTQ)
		{
			SetActionSlot(0, "IV Blocked (Tourniquet Applied)", MED82_EMenuActionType.CHECK_VITALS, false);
			AppendTreatmentSlots(1, snap, medic);
		}
		else
		{
			int iv20Count = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_IV_20G);
			int iv16Count = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_IV_16G);

			SetActionSlot(0, string.Format("Establish 20G IV [0.6x] (%1)", iv20Count), MED82_EMenuActionType.ESTABLISH_IV_20G, iv20Count > 0);
			SetActionSlot(1, string.Format("Establish 16G IV [1.0x] (%1)", iv16Count), MED82_EMenuActionType.ESTABLISH_IV_16G, iv16Count > 0);
			AppendTreatmentSlots(2, snap, medic);
		}
	}

	protected void PopulateFluidsTab(IEntity medic, bool hasAnyAccess)
	{
		int bloodCnt = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_BLOOD_BAG);
		int plasmaCnt = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_PLASMA_BAG);
		int salineCnt = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.SALINE);

		SetActionSlot(0, FormatItemLabel("Blood Bag 500mL", bloodCnt, true, hasAnyAccess), MED82_EMenuActionType.ADMIN_BLOOD_BAG, hasAnyAccess && bloodCnt > 0);
		SetActionSlot(1, FormatItemLabel("Plasma Bag 500mL", plasmaCnt, true, hasAnyAccess), MED82_EMenuActionType.ADMIN_PLASMA_BAG, hasAnyAccess && plasmaCnt > 0);
		SetActionSlot(2, FormatItemLabel("Saline Bag 500mL", salineCnt, true, hasAnyAccess), MED82_EMenuActionType.ADMIN_SALINE_BAG, hasAnyAccess && salineCnt > 0);
		SetActionSlot(3, "Check Vitals / Flow Rate", MED82_EMenuActionType.CHECK_VITALS, true);
	}

	protected void PopulateIVMedsTab(IEntity medic, bool hasAnyAccess)
	{
		int fentCnt = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_FENTANYL);
		int txaCnt = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_TXA);
		int amioCnt = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_AMIODARONE);
		int lidoCnt = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_LIDOCAINE);
		int ondaCnt = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_ONDANSETRON);
		int noreCnt = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_NOREPINEPHRINE);

		SetActionSlot(0, FormatItemLabel("Fentanyl (IV)", fentCnt, true, hasAnyAccess), MED82_EMenuActionType.ADMIN_FENTANYL, hasAnyAccess && fentCnt > 0);
		SetActionSlot(1, FormatItemLabel("TXA (IV)", txaCnt, true, hasAnyAccess), MED82_EMenuActionType.ADMIN_TXA, hasAnyAccess && txaCnt > 0);
		SetActionSlot(2, FormatItemLabel("Amiodarone (IV)", amioCnt, true, hasAnyAccess), MED82_EMenuActionType.ADMIN_AMIODARONE, hasAnyAccess && amioCnt > 0);
		SetActionSlot(3, FormatItemLabel("Lidocaine (IV)", lidoCnt, true, hasAnyAccess), MED82_EMenuActionType.ADMIN_LIDOCAINE, hasAnyAccess && lidoCnt > 0);
		SetActionSlot(4, FormatItemLabel("Ondansetron (IV)", ondaCnt, true, hasAnyAccess), MED82_EMenuActionType.ADMIN_ONDANSETRON, hasAnyAccess && ondaCnt > 0);
		SetActionSlot(5, FormatItemLabel("Norepinephrine (IV)", noreCnt, true, hasAnyAccess), MED82_EMenuActionType.ADMIN_NOREPINEPHRINE, hasAnyAccess && noreCnt > 0);
	}

	protected void PopulateMedsTab(IEntity medic)
	{
		int morphCnt = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MORPHINE);
		int epiCnt = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.ACE_MEDICAL_EPINEPHRINE_INJECTOR, true, SCR_EConsumableType.ACE_MEDICAL_EPINEPHRINE);
		int phenCnt = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.ACE_MEDICAL_PHENYLEPHRINE_INJECTOR);
		int metoCnt = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.ACE_MEDICAL_METOPROLOL_INJECTOR);
		int atroCnt = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_ATROPINE_AUTOINJECTOR);
		int naloCnt = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.MED82_NALOXONE_NASAL_SPRAY, true, SCR_EConsumableType.ACE_MEDICAL_NALOXONE_INJECTOR);
		int ammoCnt = MED82_MonitorSyncComponent.CountConsumableInInventory(medic, SCR_EConsumableType.ACE_MEDICAL_AMMONIUM_CARBONATE);

		SetActionSlot(0, string.Format("Morphine (%1)", morphCnt), MED82_EMenuActionType.ADMIN_MORPHINE, morphCnt > 0);
		SetActionSlot(1, string.Format("Epinephrine (%1)", epiCnt), MED82_EMenuActionType.ADMIN_EPINEPHRINE, epiCnt > 0);
		SetActionSlot(2, string.Format("Phenylephrine (%1)", phenCnt), MED82_EMenuActionType.ADMIN_PHENYLEPHRINE, phenCnt > 0);
		SetActionSlot(3, string.Format("Metoprolol (%1)", metoCnt), MED82_EMenuActionType.ADMIN_METOPROLOL, metoCnt > 0);
		SetActionSlot(4, string.Format("Atropine (%1)", atroCnt), MED82_EMenuActionType.ADMIN_ATROPINE, atroCnt > 0);
		SetActionSlot(5, string.Format("Naloxone (%1)", naloCnt), MED82_EMenuActionType.ADMIN_NALOXONE, naloCnt > 0);
		SetActionSlot(6, string.Format("Smelling Salts (%1)", ammoCnt), MED82_EMenuActionType.ADMIN_AMMONIUM_CARBONATE, ammoCnt > 0);
	}

	protected void PopulateAEDTab(MED82_MonitorSnapshot snap, IEntity medic)
	{
		bool padsAttached = snap && snap.AreAEDPadsAttached();
		bool aedDeploying = snap && snap.IsAEDDeploying();
		bool hasAED = MED82_AEDComponent.HasAEDInInventory(medic);
		RplId targetId = RplId.Invalid();
		if (m_TargetPatient)
			targetId = Replication.FindItemId(m_TargetPatient);
		bool hasAvailableAED = MED82_AEDComponent.HasAvailableAEDInInventory(medic, targetId);
		bool aedInUseElsewhere = (snap && snap.IsAEDInUseElsewhere()) || (hasAED && !hasAvailableAED);
		bool shockable = snap && MED82_MonitorSnapshot.IsShockableRhythm(snap.m_iCardiacRhythm);
		bool aedCharging = snap && snap.IsAEDCharging();
		bool aedCharged = snap && snap.IsAEDCharged();

		if (padsAttached)
			SetActionSlot(0, "AED: Remove Pads", MED82_EMenuActionType.AED_DETACH_PADS, true);
		else if (aedDeploying)
			SetActionSlot(0, "AED: Attaching Pads...", MED82_EMenuActionType.AED_ATTACH_PADS, false, true);
		else if (hasAvailableAED && !aedInUseElsewhere)
			SetActionSlot(0, "AED: Attach Pads", MED82_EMenuActionType.AED_ATTACH_PADS, true);
		else if (aedInUseElsewhere)
			SetActionSlot(0, "AED in use on another patient - remove pads first", MED82_EMenuActionType.AED_ATTACH_PADS, false);
		else
			SetActionSlot(0, "AED: Attach Pads [No AED]", MED82_EMenuActionType.AED_ATTACH_PADS, false);

		SetActionSlot(1, "AED: Analyze Rhythm", MED82_EMenuActionType.AED_ANALYZE, padsAttached && hasAED && !aedCharging);

		if (aedCharging)
			SetActionSlot(2, "AED: CHARGING...", MED82_EMenuActionType.AED_CHARGE, false, true);
		else if (aedCharged)
			SetActionSlot(2, "AED: DELIVER SHOCK [CHARGED]", MED82_EMenuActionType.AED_SHOCK, padsAttached && hasAED, true);
		else if (padsAttached && hasAED && shockable)
			SetActionSlot(2, "AED: Charge & Shock", MED82_EMenuActionType.AED_CHARGE, true, true);
		else
			SetActionSlot(2, "AED: Deliver Shock", MED82_EMenuActionType.AED_SHOCK, false, true);

		bool cprActive = snap && snap.IsCPRPerformed();
		bool patientDown = false;
		if (m_TargetPatient && m_TargetPatient != medic)
		{
			CharacterControllerComponent patientCtrl = m_TargetPatient.GetCharacterController();
			patientDown = patientCtrl && patientCtrl.GetLifeState() == ECharacterLifeState.INCAPACITATED;
		}

		if (cprActive)
			SetActionSlot(3, "CPR in Progress", MED82_EMenuActionType.CPR, false);
		else
			SetActionSlot(3, "Perform CPR", MED82_EMenuActionType.CPR, patientDown);

		SetActionSlot(4, "Check Vitals / Rhythm", MED82_EMenuActionType.CHECK_VITALS, true);
	}

	protected bool IsSelectedLimbTourniquetted(ECharacterHitZoneGroup group, MED82_MonitorSnapshot snap)
	{
		if (!snap)
			return false;

		switch (group)
		{
			case ECharacterHitZoneGroup.LEFTARM:
				return snap.IsTourniquetted(MED82_ETourniquetBit.LEFT_ARM);
			case ECharacterHitZoneGroup.RIGHTARM:
				return snap.IsTourniquetted(MED82_ETourniquetBit.RIGHT_ARM);
			case ECharacterHitZoneGroup.LEFTLEG:
				return snap.IsTourniquetted(MED82_ETourniquetBit.LEFT_LEG);
			case ECharacterHitZoneGroup.RIGHTLEG:
				return snap.IsTourniquetted(MED82_ETourniquetBit.RIGHT_LEG);
		}

		return false;
	}

	protected string GetBodyPartTitle(ECharacterHitZoneGroup group)
	{
		switch (group)
		{
			case ECharacterHitZoneGroup.HEAD:
				return "HEAD / AIRWAY";
			case ECharacterHitZoneGroup.UPPERTORSO:
				return "CHEST / STERNUM";
			case ECharacterHitZoneGroup.LEFTARM:
				return "LEFT ARM";
			case ECharacterHitZoneGroup.RIGHTARM:
				return "RIGHT ARM";
			case ECharacterHitZoneGroup.LEFTLEG:
				return "LEFT LEG";
			case ECharacterHitZoneGroup.RIGHTLEG:
				return "RIGHT LEG";
		}

		return "PATIENT";
	}

	protected string BuildBodyPartStatus(ECharacterHitZoneGroup group, MED82_MonitorSnapshot snap)
	{
		if (!snap)
			return "Syncing live vitals...";

		if (snap.m_bOutOfRange)
			return "Patient out of range (over 10 m)";

		array<string> tags = {};
		MED82_EAccessSite site = MED82_AccessComponent.HitZoneGroupToAccessSite(group);
		MED82_EBleedingBit regionBit = MED82_MonitorSnapshot.GroupToRegionBit(group);
		bool regionBleeding = snap.IsRegionBleeding(regionBit);

		if (group == ECharacterHitZoneGroup.HEAD)
		{
			if (snap.IsRegionBleeding(MED82_EBleedingBit.HEAD))
				tags.Insert("Bleeding");
		}
		else if (group == ECharacterHitZoneGroup.UPPERTORSO)
		{
			if (snap.IsRegionBleeding(MED82_EBleedingBit.CHEST))
				tags.Insert("Bleeding");
			if (snap.HasTensionPneumothorax())
				tags.Insert("Tension Pneumothorax");
			if (snap.GetAccessAtSite(MED82_EAccessSite.STERNUM) == MED82_EAccessType.IO_FAST1)
				tags.Insert("45mm IO Active");
			MED82_SurgeryComponent chestSurgery = GetSurgeryComponent();
			if (chestSurgery && chestSurgery.HasSevereInjury())
				tags.Insert("Severe Injury");
			if (snap.AreAEDPadsAttached())
				tags.Insert("AED Pads Attached");
			if (snap.IsAEDCharging())
				tags.Insert("AED Charging...");
			else if (snap.IsAEDCharged())
				tags.Insert("AED Charged - Ready");
		}
		else
		{
			if (group == ECharacterHitZoneGroup.LEFTARM && snap.IsRegionBleeding(MED82_EBleedingBit.LEFT_ARM))
				tags.Insert("Bleeding");
			if (group == ECharacterHitZoneGroup.RIGHTARM && snap.IsRegionBleeding(MED82_EBleedingBit.RIGHT_ARM))
				tags.Insert("Bleeding");
			if (group == ECharacterHitZoneGroup.LEFTLEG && snap.IsRegionBleeding(MED82_EBleedingBit.LEFT_LEG))
				tags.Insert("Bleeding");
			if (group == ECharacterHitZoneGroup.RIGHTLEG && snap.IsRegionBleeding(MED82_EBleedingBit.RIGHT_LEG))
				tags.Insert("Bleeding");

			if (IsSelectedLimbTourniquetted(group, snap))
				tags.Insert("Tourniquet Applied");

			MED82_SurgeryComponent surgery = GetSurgeryComponent();
			if (surgery && surgery.HasBrokenBoneOnLimb(group))
				tags.Insert("Fractured");

			MED82_EAccessType siteAcc = snap.GetAccessAtSite(site);
			if (siteAcc == MED82_EAccessType.IV_16G)
				tags.Insert("16G IV Active");
			else if (siteAcc == MED82_EAccessType.IV_20G)
				tags.Insert("20G IV Active");
		}

		if (!regionBleeding && regionBit != 0 && snap.IsRegionDamaged(regionBit))
			tags.Insert("Injured");

		if (tags.IsEmpty())
			return "Status: Normal";

		return "Status: " + SCR_StringHelper.Join(" | ", tags);
	}

	protected ButtonWidget FindButton(string widgetName)
	{
		foreach (ButtonWidget btn : m_aAllButtons)
		{
			if (btn && btn.GetName() == widgetName)
				return btn;
		}

		return null;
	}

	protected bool IsButtonUsable(Widget w)
	{
		if (!w || !m_aAllButtons.Contains(ButtonWidget.Cast(w)))
			return false;

		return w.IsVisibleInHierarchy() && w.IsEnabledInHierarchy() && w.IsFocusable();
	}

	protected void FocusButton(Widget w)
	{
		if (!w)
			return;

		if (!GetGame())
			return;

		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (workspace)
			workspace.SetFocusedWidget(w);
	}

	protected void EnsureValidFocus()
	{
		WorkspaceWidget workspace = null;
		if (GetGame())
			workspace = GetGame().GetWorkspace();
		Widget focused = null;
		if (workspace)
			focused = workspace.GetFocusedWidget();
		if (IsButtonUsable(focused))
			return;

		Widget fallback = null;
		if (!m_sLastFocusedName.IsEmpty())
		{
			ButtonWidget last = FindButton(m_sLastFocusedName);
			if (IsButtonUsable(last))
				fallback = last;
		}

		if (!fallback)
			fallback = GetFirstUsableAction();

		if (!fallback)
			fallback = GetActiveTabButton();

		if (!fallback)
			fallback = FindButton("BtnPartChest");

		FocusButton(fallback);
	}

	protected ButtonWidget GetFirstUsableAction()
	{
		for (int i = 0; i < m_aActionButtons.Count(); i++)
		{
			if (IsButtonUsable(m_aActionButtons[i]))
				return m_aActionButtons[i];
		}

		return null;
	}

	protected ButtonWidget GetLastUsableAction()
	{
		for (int i = m_aActionButtons.Count() - 1; i >= 0; i--)
		{
			if (IsButtonUsable(m_aActionButtons[i]))
				return m_aActionButtons[i];
		}

		return null;
	}

	protected ButtonWidget GetActiveTabButton()
	{
		switch (m_eActiveTab)
		{
			case MED82_EMenuTab.FLUIDS:
				return FindButton("BtnTabFluids");
			case MED82_EMenuTab.IV_MEDS:
				return FindButton("BtnTabIVMeds");
			case MED82_EMenuTab.MEDS:
				return FindButton("BtnTabMeds");
			case MED82_EMenuTab.AED:
				return FindButton("BtnTabAED");
		}

		return FindButton("BtnTabAccess");
	}

	protected ButtonWidget FindButtonById(string buttonId)
	{
		int idx = m_aButtonIds.Find(buttonId);
		if (idx < 0)
			return null;

		return m_aAllButtons[idx];
	}

	protected void OnButtonFocused(string buttonId)
	{
		ButtonWidget btn = FindButtonById(buttonId);
		if (!btn)
			return;

		m_wFocusedButton = btn;
		m_sLastFocusedName = btn.GetName();
		m_sFocusedButtonId = buttonId;
		SetFocusOverlayById(buttonId, true);

		if (buttonId.IndexOf("ACT_") == 0)
		{
			m_sFocusedActionId = buttonId;
			UpdateInventoryCount(buttonId);
		}
	}

	protected void OnButtonFocusLost(string buttonId)
	{
		if (m_sFocusedButtonId == buttonId)
			m_sFocusedButtonId = string.Empty;

		SetFocusOverlayById(buttonId, false);

		if (m_wFocusedButton == FindButtonById(buttonId))
			m_wFocusedButton = null;
	}

	protected void SetFocusOverlayById(string buttonId, bool show)
	{
		int idx = m_aButtonIds.Find(buttonId);
		if (idx < 0 || idx >= m_aFocusOverlays.Count())
			return;

		if (buttonId.IndexOf("PART_") == 0)
		{
			RefreshPartOutlines();
			return;
		}

		Widget overlay = m_aFocusOverlays[idx];
		if (overlay)
		{
			if (show)
				overlay.SetOpacity(1);
			else
				overlay.SetOpacity(0);
		}

		if (buttonId.IndexOf("ACT_") != 0)
			return;

		Widget root = GetRootWidget();
		if (!root)
			return;

		Widget border = root.FindAnyWidget(m_aAllButtons[idx].GetName() + "_FocusBorder");
		if (border)
		{
			if (show)
				border.SetOpacity(1);
			else
				border.SetOpacity(0);
		}

		int actionIndex = -1;
		for (int i = 0; i < ACTION_SLOT_COUNT; i++)
		{
			if (buttonId == string.Format("ACT_%1", i + 1))
				actionIndex = i;
		}

		if (actionIndex >= 0 && actionIndex < m_aActionLabels.Count() && m_aActionLabels[actionIndex])
		{
			if (show)
				m_aActionLabels[actionIndex].SetColor(Color(0.06, 0.06, 0.07, 1.0));
			else if (m_aActionButtons[actionIndex] && !m_aActionButtons[actionIndex].IsEnabledInHierarchy())
				m_aActionLabels[actionIndex].SetColor(Color(0.55, 0.56, 0.58, 1.0));
			else
				m_aActionLabels[actionIndex].SetColor(Color(0.96, 0.97, 0.98, 1.0));
		}
	}

	protected void OnTabLeftPressed(float value, EActionTrigger reason)
	{
		if (!IsFocused())
			return;

		CycleTab(-1);
	}

	protected void OnTabRightPressed(float value, EActionTrigger reason)
	{
		if (!IsFocused())
			return;

		CycleTab(1);
	}

	protected void CycleTab(int direction)
	{
		MED82_EMenuTab next = m_eActiveTab;
		if (direction > 0)
		{
			if (next == MED82_EMenuTab.AED)
				next = MED82_EMenuTab.ACCESS;
			else
				next = NextTab(next);
		}
		else
		{
			if (next == MED82_EMenuTab.ACCESS)
				next = MED82_EMenuTab.AED;
			else
				next = PreviousTab(next);
		}

		bool focusWasOnTab = m_wFocusedButton && IsTabButton(m_wFocusedButton);
		SelectTab(next);

		if (focusWasOnTab)
			FocusButton(GetActiveTabButton());
	}

	protected MED82_EMenuTab NextTab(MED82_EMenuTab tab)
	{
		switch (tab)
		{
			case MED82_EMenuTab.ACCESS:
				return MED82_EMenuTab.FLUIDS;
			case MED82_EMenuTab.FLUIDS:
				return MED82_EMenuTab.IV_MEDS;
			case MED82_EMenuTab.IV_MEDS:
				return MED82_EMenuTab.MEDS;
		}

		return MED82_EMenuTab.AED;
	}

	protected MED82_EMenuTab PreviousTab(MED82_EMenuTab tab)
	{
		switch (tab)
		{
			case MED82_EMenuTab.FLUIDS:
				return MED82_EMenuTab.ACCESS;
			case MED82_EMenuTab.IV_MEDS:
				return MED82_EMenuTab.FLUIDS;
			case MED82_EMenuTab.MEDS:
				return MED82_EMenuTab.IV_MEDS;
		}

		return MED82_EMenuTab.MEDS;
	}

	protected bool IsTabButton(Widget w)
	{
		string name = w.GetName();
		return name == "BtnTabAccess" || name == "BtnTabFluids" || name == "BtnTabIVMeds" || name == "BtnTabMeds" || name == "BtnTabAED";
	}

	protected void LinkNavigation(string fromName, WidgetNavigationDirection direction, string toName)
	{
		ButtonWidget from = FindButton(fromName);
		if (from)
			from.SetNavigation(direction, WidgetNavigationRuleType.EXPLICIT, toName);
	}

	protected void SetupNavigation()
	{
		LinkNavigation("BtnPartHead", WidgetNavigationDirection.DOWN, "BtnPartChest");
		LinkNavigation("BtnPartHead", WidgetNavigationDirection.LEFT, "BtnPartRightArm");
		LinkNavigation("BtnPartHead", WidgetNavigationDirection.RIGHT, "BtnPartLeftArm");

		LinkNavigation("BtnPartChest", WidgetNavigationDirection.UP, "BtnPartHead");
		LinkNavigation("BtnPartChest", WidgetNavigationDirection.LEFT, "BtnPartRightArm");
		LinkNavigation("BtnPartChest", WidgetNavigationDirection.RIGHT, "BtnPartLeftArm");
		LinkNavigation("BtnPartChest", WidgetNavigationDirection.DOWN, "BtnPartRightLeg");

		LinkNavigation("BtnPartRightArm", WidgetNavigationDirection.RIGHT, "BtnPartChest");
		LinkNavigation("BtnPartRightArm", WidgetNavigationDirection.UP, "BtnPartHead");
		LinkNavigation("BtnPartRightArm", WidgetNavigationDirection.DOWN, "BtnPartRightLeg");

		LinkNavigation("BtnPartLeftArm", WidgetNavigationDirection.LEFT, "BtnPartChest");
		LinkNavigation("BtnPartLeftArm", WidgetNavigationDirection.UP, "BtnPartHead");
		LinkNavigation("BtnPartLeftArm", WidgetNavigationDirection.DOWN, "BtnPartLeftLeg");
		LinkNavigation("BtnPartLeftArm", WidgetNavigationDirection.RIGHT, "BtnPartLeftArm");
		LinkNavigation("BtnPartRightArm", WidgetNavigationDirection.LEFT, "BtnTabAccess");

		LinkNavigation("BtnPartRightLeg", WidgetNavigationDirection.UP, "BtnPartChest");
		LinkNavigation("BtnPartRightLeg", WidgetNavigationDirection.RIGHT, "BtnPartLeftLeg");
		LinkNavigation("BtnPartRightLeg", WidgetNavigationDirection.LEFT, "BtnPartRightArm");

		LinkNavigation("BtnPartLeftLeg", WidgetNavigationDirection.UP, "BtnPartChest");
		LinkNavigation("BtnPartLeftLeg", WidgetNavigationDirection.LEFT, "BtnPartRightLeg");
		LinkNavigation("BtnPartLeftLeg", WidgetNavigationDirection.RIGHT, "BtnPartLeftArm");

		array<string> tabs = {"BtnTabAccess", "BtnTabFluids", "BtnTabIVMeds", "BtnTabMeds", "BtnTabAED"};
		for (int i = 0; i < tabs.Count(); i++)
		{
			LinkNavigation(tabs[i], WidgetNavigationDirection.LEFT, tabs[(i + tabs.Count() - 1) % tabs.Count()]);
			LinkNavigation(tabs[i], WidgetNavigationDirection.RIGHT, tabs[(i + 1) % tabs.Count()]);
			LinkNavigation(tabs[i], WidgetNavigationDirection.UP, "BtnPartChest");
		}

		LinkNavigation("BtnOpenMonitor", WidgetNavigationDirection.DOWN, "BtnClose");
		LinkNavigation("BtnOpenMonitor", WidgetNavigationDirection.LEFT, "BtnPartLeftLeg");
		LinkNavigation("BtnOpenMonitor", WidgetNavigationDirection.RIGHT, "BtnClose");
		LinkNavigation("BtnClose", WidgetNavigationDirection.UP, "BtnOpenMonitor");
		LinkNavigation("BtnClose", WidgetNavigationDirection.DOWN, "BtnClose");
		LinkNavigation("BtnClose", WidgetNavigationDirection.LEFT, "BtnOpenMonitor");

		UpdateActionNavigation();
	}

	protected void UpdateActionNavigation()
	{
		array<ButtonWidget> usable = {};
		foreach (ButtonWidget btn : m_aActionButtons)
		{
			if (IsButtonUsable(btn))
				usable.Insert(btn);
		}

		string downFromTabs = "BtnOpenMonitor";
		string upFromMonitor = "BtnTabAccess";
		if (!usable.IsEmpty())
		{
			downFromTabs = usable[0].GetName();
			upFromMonitor = usable[usable.Count() - 1].GetName();
		}

		array<string> tabs = {"BtnTabAccess", "BtnTabFluids", "BtnTabIVMeds", "BtnTabMeds", "BtnTabAED"};
		foreach (string tabName : tabs)
		{
			LinkNavigation(tabName, WidgetNavigationDirection.DOWN, downFromTabs);
		}

		ButtonWidget monitor = FindButton("BtnOpenMonitor");
		if (monitor)
			monitor.SetNavigation(WidgetNavigationDirection.UP, WidgetNavigationRuleType.EXPLICIT, upFromMonitor);

		for (int i = 0; i < usable.Count(); i++)
		{
			ButtonWidget btn = usable[i];
			string upName = "BtnTabAccess";
			if (i > 0)
				upName = usable[i - 1].GetName();

			string downName = "BtnOpenMonitor";
			if (i < usable.Count() - 1)
				downName = usable[i + 1].GetName();

			btn.SetNavigation(WidgetNavigationDirection.UP, WidgetNavigationRuleType.EXPLICIT, upName);
			btn.SetNavigation(WidgetNavigationDirection.DOWN, WidgetNavigationRuleType.EXPLICIT, downName);
			btn.SetNavigation(WidgetNavigationDirection.LEFT, WidgetNavigationRuleType.STOP, string.Empty);
			btn.SetNavigation(WidgetNavigationDirection.RIGHT, WidgetNavigationRuleType.EXPLICIT, "BtnPartRightArm");
		}
	}
}
