// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_CheckAccessUserAction : ScriptedUserAction
{
	[Attribute(uiwidget: UIWidgets.SearchComboBox, desc: "Type of the notification", enums: ParamEnumArray.FromEnum(ENotification))]
	protected ENotification m_eNotificationType;

	protected SCR_ChimeraCharacter m_pOwner;

	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		m_pOwner = SCR_ChimeraCharacter.Cast(pOwnerEntity);
	}

	override bool CanBeShownScript(IEntity user)
	{
		if (!super.CanBeShownScript(user))
			return false;

		if (!m_pOwner || user == m_pOwner)
			return false;

		SCR_ChimeraCharacter userChar = SCR_ChimeraCharacter.Cast(user);
		if (!userChar)
			return false;

		CharacterControllerComponent userController = userChar.GetCharacterController();
		if (!userController || userController.IsSwimming() || userController.IsFalling() || userController.IsGadgetInHands())
			return false;

		CharacterControllerComponent ownerController = m_pOwner.GetCharacterController();
		if (!ownerController || ownerController.GetLifeState() == ECharacterLifeState.DEAD)
			return false;

		CharacterAnimationComponent ownerAnimation = m_pOwner.GetAnimationComponent();
		if (!ownerAnimation || ownerAnimation.IsRagdollActive())
			return false;

		return true;
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		super.PerformAction(pOwnerEntity, pUserEntity);

		PlayerController playerController = GetGame().GetPlayerController();
		if (!playerController)
			return;

		ACE_Medical_NetworkComponent networkComponent = ACE_Medical_NetworkComponent.Cast(playerController.FindComponent(ACE_Medical_NetworkComponent));
		if (!networkComponent)
			return;

		networkComponent.RequestPatientStateNotification(m_eNotificationType, SCR_ChimeraCharacter.Cast(pOwnerEntity));
	}

	override bool HasLocalEffectOnlyScript()
	{
		return true;
	}
}
