// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_EstablishAccessUserAction : SCR_HealingUserAction
{
	[Attribute("#MED82-FailReason_AlreadyHasAccess", UIWidgets.EditBox, "Already has access reason")]
	protected LocalizedString m_sAlreadyHasAccess;

	[Attribute("#MED82-FailReason_LimbTourniquetted", UIWidgets.EditBox, "Tourniquet reason")]
	protected LocalizedString m_sLimbTourniquetted;

	[Attribute("#MED82-FailReason_CannotEstablish", UIWidgets.EditBox, "Cannot establish access reason")]
	protected LocalizedString m_sCannotEstablish;

	override bool CanBePerformedScript(IEntity user)
	{
		ChimeraCharacter userCharacter = ChimeraCharacter.Cast(user);
		if (!userCharacter)
			return false;

		SCR_ConsumableItemComponent consumableComponent = GetConsumableComponent(userCharacter);
		if (!consumableComponent)
			return false;

		SCR_ConsumableEffectHealthItems healthEffect = SCR_ConsumableEffectHealthItems.Cast(consumableComponent.GetConsumableEffect());
		if (!healthEffect)
			return false;

		SCR_EConsumableFailReason reason = SCR_EConsumableFailReason.NONE;
		if (!healthEffect.CanApplyEffectToHZ(GetOwner(), userCharacter, m_eHitZoneGroup, reason))
		{
			if (reason == SCR_EConsumableFailReason.ALREADY_APPLIED)
			{
				SetCannotPerformReason(m_sAlreadyHasAccess);
			}
			else
			{
				MED82_AccessComponent accessComp = null;
				IEntity owner = GetOwner();
				if (owner)
					accessComp = MED82_AccessComponent.Cast(owner.FindComponent(MED82_AccessComponent));
				MED82_EAccessSite site = MED82_AccessComponent.HitZoneGroupToAccessSite(m_eHitZoneGroup);
				if (accessComp && accessComp.IsSiteTourniquetted(site))
					SetCannotPerformReason(m_sLimbTourniquetted);
				else
					SetCannotPerformReason(m_sCannotEstablish);
			}

			return false;
		}

		return true;
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (m_eConsumableType == SCR_EConsumableType.MED82_IO_FAST1 && m_eHitZoneGroup == ECharacterHitZoneGroup.UPPERTORSO && pOwnerEntity && pOwnerEntity != pUserEntity)
		{
			if (!Replication.IsServer())
				return;

			SCR_ChimeraCharacter patient = SCR_ChimeraCharacter.Cast(pOwnerEntity);
			if (patient)
			{
				MED82_MonitorSyncComponent syncComp = MED82_MonitorSyncComponent.GetInstanceForMedic(pUserEntity);
				if (syncComp && syncComp.StartSternalIOFromWorldAction(patient, pUserEntity))
					return;
			}
		}

		super.PerformAction(pOwnerEntity, pUserEntity);
	}
}
