// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_FoldStretcherUserAction : ScriptedUserAction
{
	protected MED82_StretcherComponent m_pStretcher;
	protected SCR_ChimeraCharacter m_pAnimatingUser;

	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		super.Init(pOwnerEntity, pManagerComponent);
		if (pOwnerEntity)
			m_pStretcher = MED82_StretcherComponent.Cast(pOwnerEntity.FindComponent(MED82_StretcherComponent));
	}

	override bool CanBeShownScript(IEntity user)
	{
		if (!super.CanBeShownScript(user))
			return false;

		if (!m_pStretcher || m_pStretcher.HasSecuredPatient() || m_pStretcher.IsCarried())
			return false;

		return SCR_ChimeraCharacter.Cast(user) != null;
	}

	override bool CanBePerformedScript(IEntity user)
	{
		if (!super.CanBePerformedScript(user))
			return false;

		if (!m_pStretcher)
			return false;

		string reason;
		if (!m_pStretcher.CanFold(user, reason))
		{
			if (!reason.IsEmpty())
				SetCannotPerformReason(reason);
			return false;
		}

		return true;
	}

	override void OnActionStart(IEntity pUserEntity)
	{
		super.OnActionStart(pUserEntity);
		StartBandageActionAnim(pUserEntity);
	}

	override void OnActionCanceled(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		super.OnActionCanceled(pOwnerEntity, pUserEntity);
		StopBandageActionAnim(pUserEntity);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		super.PerformAction(pOwnerEntity, pUserEntity);
		StopBandageActionAnim(pUserEntity);

		SCR_ChimeraCharacter userChar = SCR_ChimeraCharacter.Cast(pUserEntity);
		if (!m_pStretcher || !userChar)
			return;

		m_pStretcher.FoldStretcher(userChar);
	}

	protected void StartBandageActionAnim(IEntity user)
	{
		SCR_ChimeraCharacter userChar = SCR_ChimeraCharacter.Cast(user);
		if (!userChar)
			return;

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(userChar.GetCharacterController());
		if (!controller || controller.IsUsingItem())
			return;

		CharacterAnimationComponent animComp = userChar.GetAnimationComponent();
		if (!animComp)
			return;

		TAnimGraphCommand healCmd = animComp.BindCommand("CMD_HealSelf");
		if (healCmd < 0)
			return;

		float duration = GetActionDuration();
		if (duration <= 0.0)
			duration = 2.0;

		int bodyPartInt = 0;
		SCR_CharacterDamageManagerComponent dmgMgr = SCR_CharacterDamageManagerComponent.Cast(userChar.GetDamageManager());
		if (dmgMgr)
			bodyPartInt = dmgMgr.FindAssociatedBandagingBodyPart(ECharacterHitZoneGroup.UPPERTORSO);

		ItemUseParameters params = new ItemUseParameters();
		params.SetEntity(null);
		params.SetAllowMovementDuringAction(false);
		params.SetKeepInHandAfterSuccess(true);
		params.SetCommandID(healCmd);
		params.SetCommandIntArg(1);
		params.SetCommandFloatArg(0.0);
		params.SetMaxAnimLength(duration);
		params.SetIntParam(bodyPartInt);

		if (controller.TryUseItemOverrideParams(params))
			m_pAnimatingUser = userChar;
	}

	protected void StopBandageActionAnim(IEntity user)
	{
		SCR_ChimeraCharacter targetChar = SCR_ChimeraCharacter.Cast(user);
		if (!targetChar)
			targetChar = m_pAnimatingUser;

		m_pAnimatingUser = null;
		if (!targetChar)
			return;

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(targetChar.GetCharacterController());
		if (!controller || !controller.IsUsingItem())
			return;

		CharacterAnimationComponent animComp = controller.GetAnimationComponent();
		if (!animComp)
			return;

		CharacterCommandHandlerComponent cmdHandler = animComp.GetCommandHandler();
		if (cmdHandler)
			cmdHandler.FinishItemUse(true);
	}

	override bool HasLocalEffectOnlyScript()
	{
		return false;
	}

	override bool CanBroadcastScript()
	{
		return false;
	}

	void ~MED82_FoldStretcherUserAction()
	{
		StopBandageActionAnim(m_pAnimatingUser);
	}
}
