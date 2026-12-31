// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

sealed class MED82_AEDComponentClass : ScriptComponentClass
{
}

sealed class MED82_AEDComponent : ScriptComponent
{
	static bool HasAEDInInventory(IEntity user)
	{
		if (!user)
			return false;

		SCR_InventoryStorageManagerComponent invMgr = SCR_InventoryStorageManagerComponent.Cast(user.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!invMgr)
			return false;

		return invMgr.FindItem(new MED82_AEDItemPredicate()) != null;
	}
}

sealed class MED82_AEDItemPredicate : InventorySearchPredicate
{
	void MED82_AEDItemPredicate()
	{
		QueryComponentTypes.Insert(MED82_AEDComponent);
	}
}
