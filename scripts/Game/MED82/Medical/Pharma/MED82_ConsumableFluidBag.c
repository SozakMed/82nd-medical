// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

[BaseContainerProps()]
sealed class MED82_ConsumableFluidBag : SCR_ConsumableEffectHealthItems
{
	[Attribute(uiwidget: UIWidgets.SearchComboBox, desc: "Consumable gadget type ID for this fluid bag", enums: ParamEnumArray.FromEnum(SCR_EConsumableType))]
	protected SCR_EConsumableType m_eBagConsumableType;

	[Attribute(defvalue: "2", uiwidget: UIWidgets.ComboBox, desc: "Fluid product type", enums: ParamEnumArray.FromEnum(MED82_EFluidType))]
	protected MED82_EFluidType m_eFluidType;

	[Attribute(defvalue: "500", desc: "Infusion bag volume in mL", params: "50 2000")]
	protected float m_fVolumeML;

	override bool GetDeleteOnUse()
	{
		return false;
	}

	override bool CanApplyEffect(notnull IEntity target, notnull IEntity user, out SCR_EConsumableFailReason failReason = SCR_EConsumableFailReason.NONE)
	{
		MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(target.FindComponent(MED82_AccessComponent));
		if (!accessComp || !accessComp.HasAnyVascularAccess())
		{
			failReason = SCR_EConsumableFailReason.UNDAMAGED;
			return false;
		}

		MED82_BloodComponent bloodComp = MED82_BloodComponent.Cast(target.FindComponent(MED82_BloodComponent));
		if (!bloodComp)
			return false;

		return true;
	}

	override bool CanApplyEffectToHZ(notnull IEntity target, notnull IEntity user, ECharacterHitZoneGroup group, out SCR_EConsumableFailReason failReason = SCR_EConsumableFailReason.NONE)
	{
		return CanApplyEffect(target, user, failReason);
	}

	override void ApplyEffect(notnull IEntity target, notnull IEntity user, IEntity item, ItemUseParameters animParams)
	{
		if (item)
		{
			InventoryItemComponent itemComp = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
			if (itemComp)
				itemComp.RequestUserLock(user, false);
		}

		if (!Replication.IsServer())
			return;

		MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(target.FindComponent(MED82_AccessComponent));
		if (!accessComp || !accessComp.HasAnyVascularAccess())
			return;

		MED82_BloodComponent bloodComp = MED82_BloodComponent.Cast(target.FindComponent(MED82_BloodComponent));
		if (!bloodComp)
			return;

		int medicPlayerId = 0;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			medicPlayerId = playerMgr.GetPlayerIdFromControlledEntity(user);
		if (!bloodComp.QueueInfusion(m_eFluidType, m_fVolumeML))
			return;

		if (medicPlayerId > 0)
			SCR_NotificationsComponent.SendToPlayer(medicPlayerId, ENotification.MED82_INFUSION_STARTED, Math.Round(m_fVolumeML));

		ACE_Medical_MedicationComponent medicationComp = ACE_Medical_MedicationComponent.Cast(target.FindComponent(ACE_Medical_MedicationComponent));
		if (medicationComp && item)
		{
			InventoryItemComponent itemComp = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
			if (itemComp && itemComp.GetUIInfo())
				medicationComp.AddLogEntry(itemComp.GetUIInfo().GetName(), medicPlayerId);
		}

		if (item)
			bloodComp.WrapFluidBagOnArm(user, item);
	}

	void MED82_ConsumableFluidBag()
	{
		m_eConsumableType = m_eBagConsumableType;
		m_bDeleteOnUse = false;
	}
}
