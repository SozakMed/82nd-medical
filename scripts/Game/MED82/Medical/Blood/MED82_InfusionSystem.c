// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_InfusionSystem : GameSystem
{
	protected static const float TICK_INTERVAL_SEC = 0.5;

	protected ref array<MED82_BloodComponent> m_aActiveComponents = {};
	protected ref array<MED82_BloodComponent> m_aPendingRegister = {};
	protected ref array<MED82_BloodComponent> m_aPendingUnregister = {};
	protected bool m_bIsUpdating = false;
	protected bool m_bHasPendingQueue = false;
	protected float m_fAccumulator = 0.0;

	static MED82_InfusionSystem GetInstance(BaseWorld world)
	{
		if (!world)
			return null;

		ChimeraWorld chimeraWorld = ChimeraWorld.CastFrom(world);
		if (!chimeraWorld)
			return null;

		return MED82_InfusionSystem.Cast(chimeraWorld.FindSystem(MED82_InfusionSystem));
	}

	override static void InitInfo(WorldSystemInfo outInfo)
	{
		super.InitInfo(outInfo);
		outInfo.SetAbstract(false)
			.SetUnique(true)
			.SetLocation(WorldSystemLocation.Server)
			.AddPoint(WorldSystemPoint.FixedFrame);
	}

	override bool ShouldBePaused()
	{
		return true;
	}

	override protected void OnInit()
	{
		Enable(false);
	}

	void Register(notnull MED82_BloodComponent component)
	{
		if (m_bIsUpdating)
		{
			if (!m_aPendingRegister.Contains(component))
				m_aPendingRegister.Insert(component);

			m_aPendingUnregister.RemoveItem(component);
			m_bHasPendingQueue = true;
			return;
		}

		if (m_aActiveComponents.Find(component) == -1)
			m_aActiveComponents.Insert(component);

		Enable(true);
	}

	void Unregister(MED82_BloodComponent component)
	{
		if (!component)
			return;

		if (m_bIsUpdating)
		{
			if (!m_aPendingUnregister.Contains(component))
				m_aPendingUnregister.Insert(component);

			m_aPendingRegister.RemoveItem(component);
			m_bHasPendingQueue = true;
			return;
		}

		m_aActiveComponents.RemoveItem(component);
		if (m_aActiveComponents.IsEmpty())
			Enable(false);
	}

	override protected void OnUpdate(ESystemPoint point)
	{
		BaseWorld world = GetWorld();
		if (!world)
			return;

		float timeSlice = world.GetFixedTimeSlice();
		m_fAccumulator += timeSlice;
		if (m_fAccumulator < TICK_INTERVAL_SEC)
			return;

		float step = m_fAccumulator;
		m_fAccumulator = 0.0;

		m_bIsUpdating = true;

		for (int i = m_aActiveComponents.Count() - 1; i >= 0; i--)
		{
			MED82_BloodComponent comp = m_aActiveComponents[i];
			if (!comp || !comp.TickInfusions(step))
				m_aActiveComponents.Remove(i);
		}

		m_bIsUpdating = false;
		FlushPendingQueue();

		if (m_aActiveComponents.IsEmpty())
			Enable(false);
	}

	protected void FlushPendingQueue()
	{
		if (!m_bHasPendingQueue)
			return;

		foreach (MED82_BloodComponent regComp : m_aPendingRegister)
		{
			if (regComp && !m_aActiveComponents.Contains(regComp))
				m_aActiveComponents.Insert(regComp);
		}

		foreach (MED82_BloodComponent unregComp : m_aPendingUnregister)
		{
			m_aActiveComponents.RemoveItem(unregComp);
		}

		m_aPendingRegister.Clear();
		m_aPendingUnregister.Clear();
		m_bHasPendingQueue = false;
	}
}
