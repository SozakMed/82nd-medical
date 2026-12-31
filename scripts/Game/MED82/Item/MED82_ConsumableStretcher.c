// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

[BaseContainerProps()]
sealed class MED82_ConsumableStretcher : SCR_ConsumableEffectBase
{
	override bool CanApplyEffect(notnull IEntity target, notnull IEntity user, out SCR_EConsumableFailReason failReason)
	{
		SCR_ChimeraCharacter userChar = SCR_ChimeraCharacter.Cast(user);
		if (userChar)
		{
			if (target != user)
				return false;
		}
		else
		{
			userChar = SCR_ChimeraCharacter.Cast(target);
		}

		if (!userChar || userChar.IsInVehicle())
			return false;

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(userChar.GetCharacterController());
		if (!controller || controller.GetLifeState() != ECharacterLifeState.ALIVE)
			return false;

		if (controller.IsSwimming() || controller.IsFalling())
			return false;

		if (controller.ACE_IsCarrier() || controller.ACE_IsCarried())
			return false;

		return true;
	}

	override void ApplyEffect(notnull IEntity target, notnull IEntity user, IEntity item, ItemUseParameters animParams)
	{
		if (item)
		{
			SCR_ConsumableItemComponent consumableComp = SCR_ConsumableItemComponent.Cast(item.FindComponent(SCR_ConsumableItemComponent));
			if (consumableComp)
				consumableComp.ModeClear(EGadgetMode.IN_HAND);

			InventoryItemComponent itemComp = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
			if (itemComp)
				itemComp.RequestUserLock(target, false);
		}

		if (!Replication.IsServer() || !item)
			return;

		MED82_StretcherItemComponent stretcherComp = MED82_StretcherItemComponent.Cast(item.FindComponent(MED82_StretcherItemComponent));
		if (stretcherComp)
			stretcherComp.DeployStretcher(target);
	}

	void MED82_ConsumableStretcher()
	{
		m_eConsumableType = SCR_EConsumableType.MED82_STRETCHER;
	}
}
