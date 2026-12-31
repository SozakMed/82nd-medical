// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

modded class SCR_RemoveCasualtyUserAction
{
	protected bool MED82_IsInteriorOnly()
	{
		return m_bInteriorOnly;
	}

	protected MED82_StretcherComponent MED82_FindCarriedStretcher(IEntity user)
	{
		if (!user)
			return null;

		IEntity child = user.GetChildren();
		while (child)
		{
			MED82_StretcherComponent childStretcher = MED82_StretcherComponent.Cast(child.FindComponent(MED82_StretcherComponent));
			if (childStretcher && childStretcher.IsCarried())
				return childStretcher;

			child = child.GetSibling();
		}

		SCR_CharacterControllerComponent userCharController = SCR_CharacterControllerComponent.Cast(user.FindComponent(SCR_CharacterControllerComponent));
		if (!userCharController)
			return null;

		IEntity carried = userCharController.ACE_GetCarried();
		if (!carried)
			return null;

		MED82_StretcherComponent carriedStretcher = MED82_StretcherComponent.Cast(carried.FindComponent(MED82_StretcherComponent));
		if (carriedStretcher && carriedStretcher.IsCarried())
			return carriedStretcher;

		return null;
	}

	protected bool MED82_IsPatientSlot(BaseCompartmentSlot slot)
	{
		if (!slot)
			return false;

		UIInfo uiInfo = slot.GetUIInfo();
		if (!uiInfo)
			return false;

		string slotName = uiInfo.GetName();
		slotName.ToLower();
		return slotName.Contains("patient") || slotName.Contains("stretcher");
	}

	protected UserActionContext MED82_FindOwningContext()
	{
		UserActionContext activeCtx = GetActiveContext();
		if (activeCtx)
			return activeCtx;

		IEntity owner = GetOwner();
		if (!owner)
			return null;

		BaseActionsManagerComponent actionsMgr = BaseActionsManagerComponent.Cast(owner.FindComponent(BaseActionsManagerComponent));
		if (!actionsMgr)
			return null;

		array<UserActionContext> contexts = {};
		actionsMgr.GetContextList(contexts);

		array<BaseUserAction> ctxActions = {};
		foreach (UserActionContext ctx : contexts)
		{
			if (!ctx)
				continue;

			ctxActions.Clear();
			ctx.GetActionsList(ctxActions);
			if (ctxActions.Contains(this))
				return ctx;
		}

		return null;
	}

	protected BaseCompartmentSlot MED82_FindBestCargoSlotForContext(UserActionContext ctx)
	{
		if (!ctx)
			return null;

		array<BaseUserAction> ctxActions = {};
		ctx.GetActionsList(ctxActions);

		BaseCompartmentSlot firstFreeSlot = null;
		foreach (BaseUserAction action : ctxActions)
		{
			SCR_RemoveCasualtyUserAction removeAction = SCR_RemoveCasualtyUserAction.Cast(action);
			if (!removeAction || removeAction.MED82_IsInteriorOnly())
				continue;

			BaseCompartmentSlot slot = removeAction.GetCompartmentSlot();
			if (!slot || slot.GetType() != ECompartmentType.CARGO)
				continue;

			if (slot.IsOccupied() || slot.IsReserved())
				continue;

			if (MED82_IsPatientSlot(slot))
				return slot;

			if (!firstFreeSlot)
				firstFreeSlot = slot;
		}

		return firstFreeSlot;
	}

	override bool CanBeShownScript(IEntity user)
	{
		if (CanLoadCarriedBeShown(user))
			return true;

		BaseCompartmentSlot mySlot = GetCompartmentSlot();
		if (!mySlot || !mySlot.IsOccupied())
			return false;

		return super.CanBeShownScript(user);
	}

	override protected bool CanLoadCarriedBeShown(IEntity user)
	{
		MED82_StretcherComponent stretcher = MED82_FindCarriedStretcher(user);
		if (!stretcher)
			return super.CanLoadCarriedBeShown(user);

		if (!stretcher.HasSecuredPatient() || m_bInteriorOnly)
			return false;

		BaseCompartmentSlot mySlot = GetCompartmentSlot();
		if (!mySlot || mySlot.GetType() != ECompartmentType.CARGO)
			return false;

		if (mySlot.IsOccupied() || mySlot.IsReserved())
			return false;

		IEntity vehicle = mySlot.GetVehicle();
		if (!vehicle || vehicle.FindComponent(MED82_StretcherComponent))
			return false;

		UserActionContext ctx = MED82_FindOwningContext();
		if (!ctx)
			return false;

		BaseCompartmentSlot bestSlot = MED82_FindBestCargoSlotForContext(ctx);
		return bestSlot && bestSlot == mySlot;
	}

	override bool GetActionNameScript(out string outName)
	{
		IEntity user = SCR_PlayerController.GetLocalControlledEntity();
		if (user)
		{
			MED82_StretcherComponent stretcher = MED82_FindCarriedStretcher(user);
			if (stretcher && stretcher.HasSecuredPatient() && CanLoadCarriedBeShown(user))
			{
				outName = "#MED82-UserAction_LoadPatientVehicle";
				return true;
			}
		}

		return super.GetActionNameScript(outName);
	}

	override protected bool CanLoadCarriedBePerformed(IEntity user)
	{
		MED82_StretcherComponent stretcher = MED82_FindCarriedStretcher(user);
		if (!stretcher)
			return super.CanLoadCarriedBePerformed(user);

		if (!stretcher.HasSecuredPatient() || m_bInteriorOnly)
			return false;

		BaseCompartmentSlot mySlot = GetCompartmentSlot();
		if (!mySlot || mySlot.GetType() != ECompartmentType.CARGO)
			return false;

		if (mySlot.IsOccupied() || mySlot.IsReserved())
		{
			SetCannotPerformReason("#AR-UserAction_SeatOccupied");
			return false;
		}

		return true;
	}

	override protected void PerformLoadCarriedAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		MED82_StretcherComponent stretcher = MED82_FindCarriedStretcher(pUserEntity);
		if (!stretcher)
		{
			super.PerformLoadCarriedAction(pOwnerEntity, pUserEntity);
			return;
		}

		if (!stretcher.HasSecuredPatient() || m_bInteriorOnly)
			return;

		BaseCompartmentSlot compartment = GetCompartmentSlot();
		if (!compartment || compartment.GetType() != ECompartmentType.CARGO)
			return;

		if (compartment.IsOccupied() || compartment.IsReserved())
			return;

		IEntity vehicle = compartment.GetVehicle();
		if (!vehicle || vehicle.FindComponent(MED82_StretcherComponent))
			return;

		stretcher.LoadPatientIntoVehicle(vehicle, compartment, pUserEntity);
	}
}
