// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_SecurePatientUserAction : ScriptedUserAction
{
	protected MED82_StretcherComponent m_pStretcher;
	protected ref MED82_StretcherQueryHelper m_pQueryHelper;

	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		super.Init(pOwnerEntity, pManagerComponent);
		if (pOwnerEntity)
			m_pStretcher = MED82_StretcherComponent.Cast(pOwnerEntity.FindComponent(MED82_StretcherComponent));

		m_pQueryHelper = new MED82_StretcherQueryHelper();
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

		IEntity owner = GetOwner();
		if (!m_pStretcher || !m_pQueryHelper || !owner)
			return false;

		SCR_ChimeraCharacter patient = m_pQueryHelper.FindNearestPatient(owner.GetOrigin(), m_pStretcher.GetPatientSearchRadiusM(), user, owner);
		if (!patient)
		{
			SetCannotPerformReason("#MED82-FailReason_NoEligiblePatient");
			return false;
		}

		string reason;
		if (!m_pStretcher.CanSecurePatient(patient, user, reason))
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

		if (!m_pStretcher || !m_pQueryHelper || !pOwnerEntity)
			return;

		SCR_ChimeraCharacter patient = m_pQueryHelper.FindNearestPatient(pOwnerEntity.GetOrigin(), m_pStretcher.GetPatientSearchRadiusM(), pUserEntity, pOwnerEntity);
		if (!patient)
			return;

		m_pStretcher.SecurePatient(patient, pUserEntity);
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
