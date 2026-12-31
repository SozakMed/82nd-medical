// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_StretcherQueryHelper
{
	protected static const float WALL_TRACE_HEIGHT_M = 0.65;
	protected static const float WALL_TRACE_RADIUS_M = 0.25;

	protected vector m_vOrigin;
	protected float m_fMaxRadiusM;
	protected float m_fBestDistanceM;
	protected IEntity m_pExcludeA;
	protected IEntity m_pExcludeB;

	protected SCR_ChimeraCharacter m_pBestPatient;
	protected bool m_bBestPatientIncapacitated;

	protected IEntity m_pBestLoadVehicle;
	protected BaseCompartmentSlot m_pBestLoadSlot;
	protected int m_iBestLoadPriority;

	protected IEntity m_pBestUnloadVehicle;
	protected SCR_ChimeraCharacter m_pBestUnloadPatient;
	protected BaseCompartmentSlot m_pBestUnloadSlot;
	protected bool m_bBestUnloadIncapacitated;

	static void FindGroundedTransformInFront(notnull IEntity user, float forwardDistanceM, out vector outTransform[4], IEntity excludeStretcher = null, IEntity excludePatient = null)
	{
		vector userMat[4];
		user.GetTransform(userMat);

		vector forwardDir = userMat[2];
		forwardDir[1] = 0;
		if (forwardDir.LengthSq() < 0.0001)
			forwardDir = vector.Forward;
		else
			forwardDir.Normalize();

		vector xzOffset = forwardDir * forwardDistanceM;

		array<IEntity> excludeList = {user};
		if (excludeStretcher)
			excludeList.Insert(excludeStretcher);
		if (excludePatient)
			excludeList.Insert(excludePatient);

		TraceSphere wallTrace = new TraceSphere();
		wallTrace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		wallTrace.TargetLayers = EPhysicsLayerPresets.Building;
		wallTrace.Radius = WALL_TRACE_RADIUS_M;
		wallTrace.Start = userMat[3] + WALL_TRACE_HEIGHT_M * vector.Up;
		wallTrace.End = wallTrace.Start + xzOffset;
		wallTrace.ExcludeArray = excludeList;

		BaseWorld world = null;
		if (GetGame())
			world = GetGame().GetWorld();
		float wallFraction = 1.0;
		if (world)
			wallFraction = world.TraceMove(wallTrace, null);
		vector targetPos = wallTrace.Start + xzOffset * wallFraction;

		vector angles = user.GetYawPitchRoll();
		Math3D.AnglesToMatrix(Vector(angles[0], 0, 0), outTransform);
		outTransform[3] = targetPos;

		TraceParam floorTrace = new TraceParam();
		floorTrace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		floorTrace.TargetLayers = EPhysicsLayerPresets.Building;
		floorTrace.ExcludeArray = excludeList;
		SCR_TerrainHelper.SnapAndOrientToTerrain(outTransform, trace: floorTrace);
	}

	static void FindGroundedTransformBeside(notnull IEntity referenceEntity, float sideOffsetM, out vector outTransform[4])
	{
		vector refMat[4];
		referenceEntity.GetTransform(refMat);

		vector sideDir = refMat[0];
		sideDir[1] = 0;
		if (sideDir.LengthSq() < 0.0001)
			sideDir = vector.Right;
		else
			sideDir.Normalize();

		vector xzOffset = sideDir * sideOffsetM;

		TraceSphere wallTrace = new TraceSphere();
		wallTrace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		wallTrace.TargetLayers = EPhysicsLayerPresets.Building;
		wallTrace.Radius = WALL_TRACE_RADIUS_M;
		wallTrace.Start = refMat[3] + WALL_TRACE_HEIGHT_M * vector.Up;
		wallTrace.End = wallTrace.Start + xzOffset;

		BaseWorld world = null;
		if (GetGame())
			world = GetGame().GetWorld();
		float wallFraction = 1.0;
		if (world)
			wallFraction = world.TraceMove(wallTrace, null);
		vector targetPos = wallTrace.Start + xzOffset * wallFraction;

		vector angles = referenceEntity.GetYawPitchRoll();
		Math3D.AnglesToMatrix(Vector(angles[0], 0, 0), outTransform);
		outTransform[3] = targetPos;

		TraceParam floorTrace = new TraceParam();
		floorTrace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		floorTrace.TargetLayers = EPhysicsLayerPresets.Building;
		SCR_TerrainHelper.SnapAndOrientToTerrain(outTransform, trace: floorTrace);
	}

	static bool IsCharacterEligiblePatient(SCR_ChimeraCharacter character, IEntity excludeUser = null)
	{
		if (!character || character == excludeUser)
			return false;

		if (character.IsInVehicle())
			return false;

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(character.GetCharacterController());
		if (!controller)
			return false;

		ECharacterLifeState lifeState = controller.GetLifeState();
		if (lifeState == ECharacterLifeState.DEAD)
			return false;

		if (controller.ACE_IsCarried() || controller.ACE_IsCarrier())
			return false;

		CharacterAnimationComponent animComp = character.GetAnimationComponent();
		if (animComp && animComp.IsRagdollActive())
			return false;

		if (lifeState == ECharacterLifeState.INCAPACITATED)
			return true;

		SCR_CharacterDamageManagerComponent dmgMgr = SCR_CharacterDamageManagerComponent.Cast(character.GetDamageManager());
		if (dmgMgr && (dmgMgr.IsBleeding() || dmgMgr.GetHealthScaled() < 0.99))
			return true;

		return false;
	}

	static bool IsPatientSlot(notnull BaseCompartmentSlot slot)
	{
		UIInfo uiInfo = slot.GetUIInfo();
		if (!uiInfo)
			return false;

		string slotName = uiInfo.GetName();
		slotName.ToLower();
		return slotName.Contains("patient") || slotName.Contains("stretcher");
	}

	static bool IsMedicalOrAmbulanceSlot(notnull IEntity vehicle, notnull BaseCompartmentSlot slot)
	{
		if (IsPatientSlot(slot))
			return true;

		UIInfo uiInfo = slot.GetUIInfo();
		if (uiInfo)
		{
			string slotName = uiInfo.GetName();
			slotName.ToLower();
			if (slotName.Contains("ambulance") || slotName.Contains("medical"))
				return true;
		}

		EntityPrefabData prefabData = vehicle.GetPrefabData();
		if (prefabData)
		{
			string prefabName = prefabData.GetPrefabName();
			prefabName.ToLower();
			if (prefabName.Contains("ambulance") || prefabName.Contains("medical") || prefabName.Contains("medevac"))
				return true;
		}

		return false;
	}

	static int GetLoadSlotPriority(notnull IEntity vehicle, notnull BaseCompartmentSlot slot)
	{
		if (IsPatientSlot(slot))
			return 2;

		if (IsMedicalOrAmbulanceSlot(vehicle, slot))
			return 1;

		return 0;
	}

	SCR_ChimeraCharacter FindNearestPatient(vector origin, float radiusM, IEntity excludeUser = null, IEntity excludeStretcher = null)
	{
		m_vOrigin = origin;
		m_fMaxRadiusM = radiusM;
		m_fBestDistanceM = radiusM + 0.01;
		m_pExcludeA = excludeUser;
		m_pExcludeB = excludeStretcher;
		m_pBestPatient = null;
		m_bBestPatientIncapacitated = false;

		BaseWorld world = null;
		if (GetGame())
			world = GetGame().GetWorld();
		if (world)
			world.QueryEntitiesBySphere(m_vOrigin, m_fMaxRadiusM, QueryPatientCallback);
		return m_pBestPatient;
	}

	protected bool QueryPatientCallback(IEntity entity)
	{
		if (!entity || entity == m_pExcludeA || entity == m_pExcludeB)
			return true;

		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(entity);
		if (!character)
			return true;

		if (!IsCharacterEligiblePatient(character, m_pExcludeA))
			return true;

		float dist = vector.Distance(m_vOrigin, character.GetOrigin());
		if (dist > m_fMaxRadiusM)
			return true;

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(character.GetCharacterController());
		bool isIncap = (controller && controller.GetLifeState() == ECharacterLifeState.INCAPACITATED);

		if (!m_pBestPatient || (isIncap && !m_bBestPatientIncapacitated) || (isIncap == m_bBestPatientIncapacitated && dist < m_fBestDistanceM))
		{
			m_pBestPatient = character;
			m_bBestPatientIncapacitated = isIncap;
			m_fBestDistanceM = dist;
		}

		return true;
	}

	IEntity FindNearestVehicleForLoad(vector origin, float radiusM, out BaseCompartmentSlot outSlot)
	{
		m_vOrigin = origin;
		m_fMaxRadiusM = radiusM;
		m_fBestDistanceM = radiusM + 0.01;
		m_pBestLoadVehicle = null;
		m_pBestLoadSlot = null;
		m_iBestLoadPriority = -1;

		BaseWorld world = null;
		if (GetGame())
			world = GetGame().GetWorld();
		if (world)
			world.QueryEntitiesBySphere(m_vOrigin, m_fMaxRadiusM, QueryLoadVehicleCallback);
		outSlot = m_pBestLoadSlot;
		return m_pBestLoadVehicle;
	}

	protected bool QueryLoadVehicleCallback(IEntity entity)
	{
		if (!entity)
			return true;

		if (ACE_AnimationHelperCompartment.Cast(entity))
			return true;

		if (entity.FindComponent(MED82_StretcherComponent))
			return true;

		BaseCompartmentManagerComponent compMgr = BaseCompartmentManagerComponent.Cast(entity.FindComponent(BaseCompartmentManagerComponent));
		if (!compMgr)
			return true;

		float dist = vector.Distance(m_vOrigin, entity.GetOrigin());
		if (dist > m_fMaxRadiusM)
			return true;

		array<BaseCompartmentSlot> slots = {};
		compMgr.GetCompartments(slots);

		foreach (BaseCompartmentSlot slot : slots)
		{
			if (!slot)
				continue;

			if (slot.GetType() != ECompartmentType.CARGO)
				continue;

			if (slot.IsOccupied() || slot.IsReserved())
				continue;

			int priority = GetLoadSlotPriority(entity, slot);
			if (!m_pBestLoadSlot || priority > m_iBestLoadPriority || (priority == m_iBestLoadPriority && dist < m_fBestDistanceM))
			{
				m_pBestLoadVehicle = entity;
				m_pBestLoadSlot = slot;
				m_iBestLoadPriority = priority;
				m_fBestDistanceM = dist;
			}
		}

		return true;
	}

	IEntity FindNearestVehiclePatientForUnload(vector origin, float radiusM, IEntity excludeUser, out SCR_ChimeraCharacter outPatient, out BaseCompartmentSlot outSlot)
	{
		m_vOrigin = origin;
		m_fMaxRadiusM = radiusM;
		m_fBestDistanceM = radiusM + 0.01;
		m_pExcludeA = excludeUser;
		m_pBestUnloadVehicle = null;
		m_pBestUnloadPatient = null;
		m_pBestUnloadSlot = null;
		m_bBestUnloadIncapacitated = false;

		BaseWorld world = null;
		if (GetGame())
			world = GetGame().GetWorld();
		if (world)
			world.QueryEntitiesBySphere(m_vOrigin, m_fMaxRadiusM, QueryUnloadVehicleCallback);
		outPatient = m_pBestUnloadPatient;
		outSlot = m_pBestUnloadSlot;
		return m_pBestUnloadVehicle;
	}

	protected bool QueryUnloadVehicleCallback(IEntity entity)
	{
		if (!entity)
			return true;

		if (ACE_AnimationHelperCompartment.Cast(entity))
			return true;

		if (entity.FindComponent(MED82_StretcherComponent))
			return true;

		BaseCompartmentManagerComponent compMgr = BaseCompartmentManagerComponent.Cast(entity.FindComponent(BaseCompartmentManagerComponent));
		if (!compMgr)
			return true;

		float dist = vector.Distance(m_vOrigin, entity.GetOrigin());
		if (dist > m_fMaxRadiusM)
			return true;

		array<BaseCompartmentSlot> slots = {};
		compMgr.GetCompartments(slots);

		foreach (BaseCompartmentSlot slot : slots)
		{
			if (!slot || !slot.IsOccupied())
				continue;

			SCR_ChimeraCharacter occupant = SCR_ChimeraCharacter.Cast(slot.GetOccupant());
			if (!occupant || occupant == m_pExcludeA)
				continue;

			SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(occupant.GetCharacterController());
			if (!controller || controller.GetLifeState() == ECharacterLifeState.DEAD)
				continue;

			bool isIncap = (controller.GetLifeState() == ECharacterLifeState.INCAPACITATED);
			SCR_CharacterDamageManagerComponent dmgMgr = SCR_CharacterDamageManagerComponent.Cast(occupant.GetDamageManager());
			bool isInjured = (dmgMgr && (dmgMgr.IsBleeding() || dmgMgr.GetHealthScaled() < 0.99));

			if (!isIncap && !isInjured)
				continue;

			if (!m_pBestUnloadPatient || (isIncap && !m_bBestUnloadIncapacitated) || (isIncap == m_bBestUnloadIncapacitated && dist < m_fBestDistanceM))
			{
				m_pBestUnloadVehicle = entity;
				m_pBestUnloadPatient = occupant;
				m_pBestUnloadSlot = slot;
				m_bBestUnloadIncapacitated = isIncap;
				m_fBestDistanceM = dist;
			}
		}

		return true;
	}
}
