// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_PlaceStretcherUserAction : ScriptedUserAction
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

		if (!m_pStretcher || !m_pStretcher.IsCarried())
			return false;

		return m_pStretcher.GetCarrier() == user;
	}

	override bool CanBePerformedScript(IEntity user)
	{
		if (!super.CanBePerformedScript(user))
			return false;

		if (!m_pStretcher || !m_pStretcher.IsCarried())
			return false;

		return m_pStretcher.GetCarrier() == user;
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		super.PerformAction(pOwnerEntity, pUserEntity);

		if (!m_pStretcher || !pUserEntity)
			return;

		if (m_pStretcher.GetCarrier() != pUserEntity)
			return;

		m_pStretcher.PlaceStretcher(pUserEntity);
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
