// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_UnloadPatientVehicleUserAction : ScriptedUserAction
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

		IEntity owner = GetOwner();
		if (!m_pStretcher || !m_pQueryHelper || !owner || m_pStretcher.HasSecuredPatient() || m_pStretcher.IsCarried())
			return false;

		if (!SCR_ChimeraCharacter.Cast(user))
			return false;

		SCR_ChimeraCharacter patient;
		BaseCompartmentSlot slot;
		IEntity vehicle = m_pQueryHelper.FindNearestVehiclePatientForUnload(owner.GetOrigin(), m_pStretcher.GetVehicleSearchRadiusM(), user, patient, slot);
		return vehicle && patient && slot;
	}

	override bool CanBePerformedScript(IEntity user)
	{
		if (!super.CanBePerformedScript(user))
			return false;

		IEntity owner = GetOwner();
		if (!m_pStretcher || !m_pQueryHelper || !owner)
			return false;

		SCR_ChimeraCharacter patient;
		BaseCompartmentSlot slot;
		IEntity vehicle = m_pQueryHelper.FindNearestVehiclePatientForUnload(owner.GetOrigin(), m_pStretcher.GetVehicleSearchRadiusM(), user, patient, slot);
		if (!vehicle || !patient || !slot)
		{
			SetCannotPerformReason("#MED82-FailReason_NoVehiclePatient");
			return false;
		}

		return true;
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		super.PerformAction(pOwnerEntity, pUserEntity);

		if (!m_pStretcher || !m_pQueryHelper || !pOwnerEntity)
			return;

		SCR_ChimeraCharacter patient;
		BaseCompartmentSlot slot;
		IEntity vehicle = m_pQueryHelper.FindNearestVehiclePatientForUnload(pOwnerEntity.GetOrigin(), m_pStretcher.GetVehicleSearchRadiusM(), pUserEntity, patient, slot);
		if (!vehicle || !patient || !slot)
			return;

		m_pStretcher.UnloadPatientFromVehicle(patient, slot, pUserEntity);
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
