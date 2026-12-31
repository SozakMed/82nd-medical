// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

modded class SCR_CharacterDamageManagerComponent : SCR_DamageManagerComponent
{
	override void OnDamage(notnull BaseDamageContext damageContext)
	{
		super.OnDamage(damageContext);

		if (!Replication.IsServer())
			return;

		if (damageContext.damageValue <= 0)
			return;

		EDamageType dmgType = damageContext.damageType;
		if (dmgType == EDamageType.HEALING || dmgType == EDamageType.REGENERATION || dmgType == EDamageType.BLEEDING)
			return;

		IEntity owner = GetOwner();
		if (!owner)
			return;

		ECharacterHitZoneGroup hzGroup = ECharacterHitZoneGroup.VIRTUAL;
		SCR_CharacterHitZone struckHZ = SCR_CharacterHitZone.Cast(damageContext.struckHitZone);
		if (struckHZ)
			hzGroup = struckHZ.GetHitZoneGroup();

		MED82_SurgeryComponent surgeryComp = MED82_SurgeryComponent.Cast(owner.FindComponent(MED82_SurgeryComponent));
		if (surgeryComp)
			surgeryComp.OnTraumaDamageServer(dmgType, hzGroup, damageContext.damageValue);
	}
}
