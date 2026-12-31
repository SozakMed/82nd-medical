// 82nd Medical (MED82_Medical) - derived from / extending ACE Anvil
// Copyright (C) 2024 acemod
// Copyright (C) 2026 82nd Medical mod authors
// Modified by the 82nd Medical mod authors, 2026: Extends ACE_SelectionMenuEntry to add radial menu entries for the MED82 Medical Menu and Patient Monitor.
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_OpenMedicalMenuUserAction : ScriptedUserAction
{
	protected SCR_ChimeraCharacter m_pOwner;

	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		m_pOwner = SCR_ChimeraCharacter.Cast(pOwnerEntity);
	}

	override bool CanBeShownScript(IEntity user)
	{
		if (!super.CanBeShownScript(user) || !m_pOwner)
			return false;

		SCR_ChimeraCharacter userChar = SCR_ChimeraCharacter.Cast(user);
		if (!userChar)
			return false;

		CharacterControllerComponent userController = userChar.GetCharacterController();
		if (!userController)
			return false;

		if (userController.IsSwimming() || userController.IsFalling())
			return false;

		CharacterControllerComponent ownerController = m_pOwner.GetCharacterController();
		if (!ownerController)
			return false;

		if (ownerController.GetLifeState() == ECharacterLifeState.DEAD)
			return false;

		return true;
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		super.PerformAction(pOwnerEntity, pUserEntity);

		SCR_ChimeraCharacter patient = SCR_ChimeraCharacter.Cast(pOwnerEntity);
		if (!patient)
			return;

		MED82_MedicalMenu.OpenForPatient(patient);
	}

	override bool HasLocalEffectOnlyScript()
	{
		return true;
	}
}

[BaseContainerProps(configRoot: true), SCR_BaseContainerCustomTitleUIInfo("Name")]
sealed class MED82_OpenMedicalMenuRadialEntry : ACE_SelectionMenuEntry
{
	[Attribute("0", UIWidgets.CheckBox, "Always target self")]
	protected bool m_bTargetSelf;

	override protected void OnPerform()
	{
		SCR_ChimeraCharacter targetChar = null;

		if (!m_bTargetSelf)
		{
			CameraManager cameraMgr = GetGame().GetCameraManager();
			if (cameraMgr)
			{
				PlayerCamera camera = PlayerCamera.Cast(cameraMgr.CurrentCamera());
				if (camera)
					targetChar = SCR_ChimeraCharacter.Cast(camera.GetCursorTarget());
			}
		}

		if (!targetChar)
			targetChar = SCR_ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());

		if (!targetChar)
			return;

		MED82_MedicalMenu.OpenForPatient(targetChar);
	}
}

[BaseContainerProps(configRoot: true), SCR_BaseContainerCustomTitleUIInfo("Name")]
sealed class MED82_OpenPatientMonitorRadialEntry : ACE_SelectionMenuEntry
{
	override protected void OnPerform()
	{
		SCR_ChimeraCharacter targetChar = null;

		CameraManager cameraMgr = GetGame().GetCameraManager();
		if (cameraMgr)
		{
			PlayerCamera camera = PlayerCamera.Cast(cameraMgr.CurrentCamera());
			if (camera)
				targetChar = SCR_ChimeraCharacter.Cast(camera.GetCursorTarget());
		}

		if (!targetChar)
			targetChar = SCR_ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());

		if (!targetChar)
			return;

		MED82_PatientMonitorMenu.OpenForPatient(targetChar);
	}
}

sealed class MED82_MenuInputComponentClass : ScriptComponentClass
{
}

sealed class MED82_MenuInputComponent : ScriptComponent
{
	protected static const string OPEN_SELF_MENU_ACTION = "MED82_OpenSelfMedicalMenu";

	override protected void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		SetEventMask(owner, EntityEvent.INIT);
	}

	override protected void EOnInit(IEntity owner)
	{
		super.EOnInit(owner);

		if (!GetGame().InPlayMode())
			return;

		PlayerController pc = PlayerController.Cast(owner);
		if (!pc || pc != GetGame().GetPlayerController())
			return;

		InputManager inputMgr = GetGame().GetInputManager();
		if (inputMgr)
			inputMgr.AddActionListener(OPEN_SELF_MENU_ACTION, EActionTrigger.DOWN, OnOpenSelfMenuAction);
	}

	protected void OnOpenSelfMenuAction(float value, EActionTrigger reason)
	{
		MenuManager menuMgr = GetGame().GetMenuManager();
		if (menuMgr && menuMgr.IsAnyMenuOpen())
			return;

		SCR_ChimeraCharacter localChar = SCR_ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());
		if (!localChar)
			return;

		MED82_MedicalMenu.OpenForPatient(localChar);
	}

	override protected void OnDelete(IEntity owner)
	{
		if (GetGame())
		{
			InputManager inputMgr = GetGame().GetInputManager();
			if (inputMgr)
				inputMgr.RemoveActionListener(OPEN_SELF_MENU_ACTION, EActionTrigger.DOWN, OnOpenSelfMenuAction);
		}

		super.OnDelete(owner);
	}
}
