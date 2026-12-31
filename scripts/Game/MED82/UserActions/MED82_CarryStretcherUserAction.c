// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_CarryStretcherUserAction : ScriptedUserAction
{
	protected MED82_StretcherComponent m_pStretcher;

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

		if (!m_pStretcher || m_pStretcher.IsCarried())
			return false;

		return SCR_ChimeraCharacter.Cast(user) != null;
	}

	override bool CanBePerformedScript(IEntity user)
	{
		if (!super.CanBePerformedScript(user))
			return false;

		SCR_ChimeraCharacter userChar = SCR_ChimeraCharacter.Cast(user);
		if (!m_pStretcher || !userChar)
			return false;

		string reason;
		if (!m_pStretcher.CanStartCarry(userChar, reason))
		{
			if (!reason.IsEmpty())
				SetCannotPerformReason(reason);
			return false;
		}

		return true;
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		super.PerformAction(pOwnerEntity, pUserEntity);

		SCR_ChimeraCharacter userChar = SCR_ChimeraCharacter.Cast(pUserEntity);
		if (!m_pStretcher || !userChar)
			return;

		m_pStretcher.StartCarry(userChar);
	}

	override bool HasLocalEffectOnlyScript()
	{
		return false;
	}

	override bool CanBroadcastScript()
	{
		return false;
	}
}
