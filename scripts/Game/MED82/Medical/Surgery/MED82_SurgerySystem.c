// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_SurgerySystem : GameSystem
{
	protected static const float TICK_INTERVAL_S = 1.0;

	protected ref array<MED82_SurgeryComponent> m_aComponents = {};
	protected ref array<MED82_SurgeryComponent> m_aPendingRegister = {};
	protected ref array<MED82_SurgeryComponent> m_aPendingUnregister = {};
	protected bool m_bIsUpdating = false;
	protected bool m_bHasPendingQueue = false;
	protected float m_fAccumulatorS = 0.0;

	static MED82_SurgerySystem GetInstance(ChimeraWorld world)
	{
		if (!world)
			return null;

		return MED82_SurgerySystem.Cast(world.FindSystem(MED82_SurgerySystem));
	}

	override static void InitInfo(WorldSystemInfo outInfo)
	{
		super.InitInfo(outInfo);
		outInfo.SetAbstract(false)
			.SetUnique(true)
			.SetLocation(WorldSystemLocation.Server)
			.AddPoint(WorldSystemPoint.Frame);
	}

	override bool ShouldBePaused()
	{
		return true;
	}

	override protected void OnInit()
	{
		super.OnInit();

		if (m_aComponents.IsEmpty())
			Enable(false);
	}

	void Register(MED82_SurgeryComponent component)
	{
		if (!component)
			return;

		if (m_bIsUpdating)
		{
			if (!m_aPendingRegister.Contains(component))
				m_aPendingRegister.Insert(component);

			m_aPendingUnregister.RemoveItem(component);
			m_bHasPendingQueue = true;
			return;
		}

		if (!m_aComponents.Contains(component))
			m_aComponents.Insert(component);

		if (!IsEnabled())
			Enable(true);
	}

	void Unregister(MED82_SurgeryComponent component)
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

		m_aComponents.RemoveItem(component);

		if (m_aComponents.IsEmpty())
			Enable(false);
	}

	override protected void OnUpdate(ESystemPoint point)
	{
		BaseWorld world = GetWorld();
		if (!world)
			return;

		float timeSlice = world.GetTimeSlice();
		if (timeSlice <= 0.0)
			return;

		m_fAccumulatorS += timeSlice;
		if (m_fAccumulatorS < TICK_INTERVAL_S)
			return;

		float dt = m_fAccumulatorS;
		m_fAccumulatorS = 0.0;

		m_bIsUpdating = true;

		for (int i = m_aComponents.Count() - 1; i >= 0; i--)
		{
			MED82_SurgeryComponent comp = m_aComponents[i];
			if (!comp || !comp.GetOwner())
			{
				m_aComponents.Remove(i);
				continue;
			}

			comp.TickSurgery(dt);
		}

		m_bIsUpdating = false;
		FlushPendingQueue();

		if (m_aComponents.IsEmpty())
			Enable(false);
	}

	protected void FlushPendingQueue()
	{
		if (!m_bHasPendingQueue)
			return;

		foreach (MED82_SurgeryComponent regComp : m_aPendingRegister)
		{
			if (regComp && !m_aComponents.Contains(regComp))
				m_aComponents.Insert(regComp);
		}

		foreach (MED82_SurgeryComponent unregComp : m_aPendingUnregister)
		{
			m_aComponents.RemoveItem(unregComp);
		}

		m_aPendingRegister.Clear();
		m_aPendingUnregister.Clear();
		m_bHasPendingQueue = false;
	}
}
