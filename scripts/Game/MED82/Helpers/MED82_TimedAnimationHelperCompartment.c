// 82nd Medical (MED82_Medical) - derived from / extending ACE Anvil
// Copyright (C) 2024 acemod
// Copyright (C) 2026 82nd Medical mod authors
// Modified by the 82nd Medical mod authors, 2026: Extends ACE_AnimationHelperCompartment with timed duration, hand/ground prop staging, and clean exit handling.
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_TimedAnimationHelperCompartmentClass : ACE_AnimationHelperCompartmentClass
{
}

sealed class MED82_TimedAnimationHelperCompartment : ACE_AnimationHelperCompartment
{
	[Attribute(defvalue: "4.5", desc: "Duration in seconds before the timed medical animation completes and terminates")]
	protected float m_fDurationSeconds;

	[Attribute(defvalue: "40.0", desc: "Downward 1st-person camera pitch in degrees while performing this treatment")]
	protected float m_fCameraPitchDeg;

	[Attribute(defvalue: "", uiwidget: UIWidgets.ResourceNamePicker, params: "et", desc: "Optional visual prop prefab spawned on the ground beside the medic during this animation")]
	protected ResourceName m_sGroundPropPrefab;

	[Attribute(defvalue: "0.24 0 0.36", desc: "Local offset (right, up, forward) for the optional ground visual prop")]
	protected vector m_vGroundPropOffset;

	[Attribute(defvalue: "0.0", desc: "Additional yaw rotation in degrees for the optional ground visual prop")]
	protected float m_fGroundPropYawDeg;

	[Attribute(defvalue: "0.0", desc: "Delay in seconds after animation start before spawning the optional ground visual prop")]
	protected float m_fGroundPropDelaySeconds;

	[Attribute(defvalue: "", uiwidget: UIWidgets.ResourceNamePicker, params: "et", desc: "Optional visual prop prefab attached to the performer hand bone during this animation")]
	protected ResourceName m_sHandPropPrefab;

	[Attribute(defvalue: "0.0", desc: "Delay in seconds after animation start before spawning the optional hand visual prop")]
	protected float m_fHandPropDelaySeconds;

	[Attribute(defvalue: "RightHandProp", desc: "Bone name on the performer skeleton to attach the optional hand visual prop")]
	protected string m_sHandPropBoneName;

	[Attribute(defvalue: "", uiwidget: UIWidgets.ResourceNamePicker, params: "et", desc: "Optional second-stage hand prop prefab swapped onto the hand bone mid-animation (e.g. opened AED or Surgical Kit)")]
	protected ResourceName m_sHandPropPrefab2;

	[Attribute(defvalue: "0.0", desc: "Delay in seconds after animation start before swapping to the second-stage hand prop")]
	protected float m_fHandProp2DelaySeconds;

	[Attribute(defvalue: "", uiwidget: UIWidgets.ResourceNamePicker, params: "et", desc: "Optional third-stage hand prop prefab swapped onto the hand bone (e.g. suture needle after setting open kit down)")]
	protected ResourceName m_sHandPropPrefab3;

	[Attribute(defvalue: "0.0", desc: "Delay in seconds after animation start before swapping to the third-stage hand prop")]
	protected float m_fHandProp3DelaySeconds;

	[Attribute(defvalue: "0.0", desc: "Optional time in seconds after animation start to hide/remove the hand prop (e.g. when setting AED onto ground)")]
	protected float m_fHandPropHideSeconds;

	[Attribute(defvalue: "0", desc: "If true, suppress hand prop spawning whenever m_bSuppressGroundProp is true (e.g. AED already deployed)")]
	protected bool m_bSuppressHandPropWithGround;

	[RplProp(onRplName: "OnSuppressGroundPropChanged")]
	protected bool m_bSuppressGroundProp = false;

	protected IEntity m_pGroundProp;
	protected IEntity m_pHandProp;

	protected static const int ENTRY_SAFETY_TIMEOUT_MS = 12000;
	protected static const int EXIT_FALLBACK_INTERVAL_MS = 250;
	protected static const int EXIT_FALLBACK_MAX_RETRIES = 12;

	protected int m_iExitFallbackRetries = 0;

	protected bool m_bCompleted = false;
	protected bool m_bTerminated = false;
	protected ref ScriptInvokerVoid m_OnCompleted;

	protected ScriptCallQueue GetSafeCallqueue()
	{
		if (!GetGame())
			return null;

		return GetGame().GetCallqueue();
	}

	override void Init(SCR_ChimeraCharacter performer)
	{
		super.Init(performer);

		if (Replication.IsServer())
		{
			ScriptCallQueue callQueue = GetSafeCallqueue();
			if (callQueue)
				callQueue.CallLater(OnEntrySafetyTimeout, ENTRY_SAFETY_TIMEOUT_MS, false);
		}
	}

	override protected void AttachHandlers()
	{
		super.AttachHandlers();

		SpawnVisualPropsLocal();

		if (!Replication.IsServer())
			return;

		ScriptCallQueue callQueue = GetSafeCallqueue();
		if (!callQueue)
			return;

		callQueue.Remove(OnEntrySafetyTimeout);

		int durationMs = Math.Round(Math.Max(m_fDurationSeconds, 0.5) * 1000.0);
		callQueue.CallLater(OnDurationElapsed, durationMs, false);
	}

	override protected void OnCompartmentLeft()
	{
		DestroyVisualPropsLocal();

		if (Replication.IsServer())
		{
			ScriptCallQueue callQueue = GetSafeCallqueue();
			if (callQueue)
			{
				callQueue.Remove(OnDurationElapsed);
				callQueue.Remove(OnEntrySafetyTimeout);
				callQueue.Remove(OnExitFallback);
				callQueue.Remove(Terminate);
			}
		}

		m_bTerminated = true;
		super.OnCompartmentLeft();
	}

	override void Terminate()
	{

		if (!m_pPerformer || m_pPerformer.IsDeleted())
		{
			CleanupUnenteredHelper();
			return;
		}

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(m_pPerformer.GetCharacterController());
		SCR_CompartmentAccessComponent compartmentAccess = SCR_CompartmentAccessComponent.Cast(m_pPerformer.FindComponent(SCR_CompartmentAccessComponent));
		if (!controller || !compartmentAccess || controller.GetLifeState() != ECharacterLifeState.ALIVE)
		{
			DestroyVisualPropsLocal();
			super.Terminate();
			return;
		}

		if (!m_bInitDone)
		{
			DestroyVisualPropsLocal();
			super.Terminate();
			return;
		}

		if (ACE_AnimationTools.GetHelperCompartment(m_pPerformer) != this)
		{

			if (!m_bTerminated)
				OnCompartmentLeft();
			return;
		}

		vector exitTransform[4];
		GetWorldTransform(exitTransform);
		compartmentAccess.ACE_MoveOutVehicle(exitTransform, false, true);

		RplComponent performerRpl = RplComponent.Cast(m_pPerformer.FindComponent(RplComponent));
		if (performerRpl)
			performerRpl.ForceNodeMovement(GetOrigin());

		if (Replication.IsServer())
		{
			m_iExitFallbackRetries = 0;
			ScriptCallQueue callQueue = GetSafeCallqueue();
			if (callQueue)
			{
				callQueue.Remove(OnExitFallback);
				callQueue.CallLater(OnExitFallback, EXIT_FALLBACK_INTERVAL_MS, true);
			}
		}
	}

	protected void OnExitFallback()
	{
		if (!Replication.IsServer() || m_bTerminated)
		{
			ScriptCallQueue callQueue = GetSafeCallqueue();
			if (callQueue)
				callQueue.Remove(OnExitFallback);
			return;
		}

		if (!m_pPerformer || m_pPerformer.IsDeleted() || ACE_AnimationTools.GetHelperCompartment(m_pPerformer) != this)
		{
			ScriptCallQueue callQueue = GetSafeCallqueue();
			if (callQueue)
				callQueue.Remove(OnExitFallback);

			if (!m_bTerminated)
				OnCompartmentLeft();
			return;
		}

		m_iExitFallbackRetries++;

		SCR_CompartmentAccessComponent compartmentAccess = SCR_CompartmentAccessComponent.Cast(m_pPerformer.FindComponent(SCR_CompartmentAccessComponent));
		if (compartmentAccess)
		{
			vector exitTransform[4];
			GetWorldTransform(exitTransform);
			compartmentAccess.ACE_MoveOutVehicle(exitTransform, false, true);

			RplComponent performerRpl = RplComponent.Cast(m_pPerformer.FindComponent(RplComponent));
			if (performerRpl)
				performerRpl.ForceNodeMovement(GetOrigin());
		}

		if (m_iExitFallbackRetries >= EXIT_FALLBACK_MAX_RETRIES)
		{
			ScriptCallQueue exitQueue = GetSafeCallqueue();
			if (exitQueue)
				exitQueue.Remove(OnExitFallback);

			if (!m_bTerminated)
				OnCompartmentLeft();
		}
	}

	protected void OnDurationElapsed()
	{
		if (!Replication.IsServer() || m_bCompleted || m_bTerminated)
			return;

		if (!m_pPerformer || m_pPerformer.IsDeleted())
		{
			Terminate();
			return;
		}

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(m_pPerformer.FindComponent(SCR_CharacterControllerComponent));
		if (!controller || controller.GetLifeState() != ECharacterLifeState.ALIVE)
		{
			Terminate();
			return;
		}

		m_bCompleted = true;

		if (m_OnCompleted)
			m_OnCompleted.Invoke();

		Terminate();
	}

	protected void OnEntrySafetyTimeout()
	{
		if (!Replication.IsServer() || m_bInitDone || m_bTerminated)
			return;

		CleanupUnenteredHelper();
	}

	protected void CleanupUnenteredHelper()
	{
		if (m_pPerformer && !m_pPerformer.IsDeleted())
		{
			SCR_CompartmentAccessComponent compartmentAccess = SCR_CompartmentAccessComponent.Cast(m_pPerformer.FindComponent(SCR_CompartmentAccessComponent));
			if (compartmentAccess)
			{
				compartmentAccess.GetOnCompartmentEntered().Remove(OnCompartmentEntered);
				compartmentAccess.ACE_SetIsRequestingGettingIn(false);
			}
		}

		if (!m_bTerminated)
			OnCompartmentLeft();
	}

	void ForceTerminateOnOwnerDelete()
	{
		if (m_bTerminated)
			return;

		if (!m_bInitDone || !m_pPerformer || m_pPerformer.IsDeleted())
		{
			CleanupUnenteredHelper();
			return;
		}

		Terminate();
	}

	void SetDurationSeconds(float durationSeconds)
	{
		if (durationSeconds <= 0.0)
			return;

		m_fDurationSeconds = durationSeconds;

		if (m_bInitDone && Replication.IsServer() && !m_bCompleted && !m_bTerminated)
		{
			ScriptCallQueue callQueue = GetSafeCallqueue();
			if (!callQueue)
				return;

			callQueue.Remove(OnDurationElapsed);
			int durationMs = Math.Round(Math.Max(m_fDurationSeconds, 0.5) * 1000.0);
			callQueue.CallLater(OnDurationElapsed, durationMs, false);
		}
	}

	void SetSuppressGroundProp(bool suppress)
	{
		m_bSuppressGroundProp = suppress;
		if (Replication.IsServer())
			Replication.BumpMe();

		OnSuppressGroundPropChanged();
	}

	protected void OnSuppressGroundPropChanged()
	{
		if (!m_bSuppressGroundProp)
			return;

		ScriptCallQueue callQueue = GetSafeCallqueue();
		if (callQueue)
		{
			callQueue.Remove(SpawnGroundPropLocal);
			if (m_bSuppressHandPropWithGround)
			{
				callQueue.Remove(SpawnHandPropLocal);
				callQueue.Remove(SpawnHandProp2Local);
				callQueue.Remove(SpawnHandProp3Local);
				callQueue.Remove(HideHandPropLocal);
			}
		}

		if (m_pGroundProp)
		{
			if (!m_pGroundProp.IsDeleted())
				SCR_EntityHelper.DeleteEntityAndChildren(m_pGroundProp);
			m_pGroundProp = null;
		}

		if (m_bSuppressHandPropWithGround)
			HideHandPropLocal();
	}

	protected bool IsPerformerAlive()
	{
		if (!m_pPerformer || m_pPerformer.IsDeleted())
			return false;

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(m_pPerformer.GetCharacterController());
		if (!controller || controller.GetLifeState() != ECharacterLifeState.ALIVE)
			return false;

		return true;
	}

	protected void SpawnVisualPropsLocal()
	{
		if (System.IsConsoleApp() || !GetGame() || !GetGame().InPlayMode())
			return;

		DestroyVisualPropsLocal();

		ScriptCallQueue callQueue = GetSafeCallqueue();

		if (!m_bSuppressGroundProp && !m_sGroundPropPrefab.IsEmpty())
		{
			int gDelayMs = Math.Round(Math.Max(m_fGroundPropDelaySeconds, 0.0) * 1000.0);
			if (gDelayMs > 0 && callQueue)
				callQueue.CallLater(SpawnGroundPropLocal, gDelayMs, false);
			else
				SpawnGroundPropLocal();
		}

		bool suppressHand = m_bSuppressHandPropWithGround && m_bSuppressGroundProp;
		if (!suppressHand)
		{
			if (!m_sHandPropPrefab.IsEmpty())
			{
				int delayMs = Math.Round(Math.Max(m_fHandPropDelaySeconds, 0.0) * 1000.0);
				if (delayMs > 0 && callQueue)
					callQueue.CallLater(SpawnHandPropLocal, delayMs, false);
				else
					SpawnHandPropLocal();
			}

			if (!m_sHandPropPrefab2.IsEmpty() && callQueue)
			{
				int delay2Ms = Math.Round(Math.Max(m_fHandProp2DelaySeconds, 0.0) * 1000.0);
				if (delay2Ms > 0)
					callQueue.CallLater(SpawnHandProp2Local, delay2Ms, false);
				else
					SpawnHandProp2Local();
			}

			if (!m_sHandPropPrefab3.IsEmpty() && callQueue)
			{
				int delay3Ms = Math.Round(Math.Max(m_fHandProp3DelaySeconds, 0.0) * 1000.0);
				if (delay3Ms > 0)
					callQueue.CallLater(SpawnHandProp3Local, delay3Ms, false);
				else
					SpawnHandProp3Local();
			}

			if (m_fHandPropHideSeconds > 0.0 && callQueue)
			{
				int hideMs = Math.Round(m_fHandPropHideSeconds * 1000.0);
				callQueue.CallLater(HideHandPropLocal, hideMs, false);
			}
		}
	}

	protected void SpawnGroundPropLocal()
	{
		if (m_bTerminated || m_bSuppressGroundProp || !IsPerformerAlive() || System.IsConsoleApp() || !GetGame() || !GetGame().InPlayMode())
			return;

		if (m_sGroundPropPrefab.IsEmpty() || (m_pGroundProp && !m_pGroundProp.IsDeleted()))
			return;

		Resource gRes = Resource.Load(m_sGroundPropPrefab);
		if (!gRes || !gRes.IsValid())
			return;

		vector helperMat[4];
		GetWorldTransform(helperMat);
		vector pos = helperMat[3]
			+ helperMat[0] * m_vGroundPropOffset[0]
			+ helperMat[1] * m_vGroundPropOffset[1]
			+ helperMat[2] * m_vGroundPropOffset[2];

		BaseWorld world = GetWorld();
		if (world)
		{
			float surfY = world.GetSurfaceY(pos[0], pos[2]);
			if (Math.AbsFloat(surfY - pos[1]) < 0.6)
				pos[1] = surfY;
		}

		vector angles = Math3D.MatrixToAngles(helperMat);
		angles[0] = angles[0] + m_fGroundPropYawDeg;
		angles[1] = 0.0;
		angles[2] = 0.0;

		EntitySpawnParams spawnParams = new EntitySpawnParams();
		spawnParams.TransformMode = ETransformMode.WORLD;
		Math3D.AnglesToMatrix(angles, spawnParams.Transform);
		spawnParams.Transform[3] = pos;

		m_pGroundProp = GetGame().SpawnEntityPrefabLocal(gRes, world, spawnParams);
	}

	protected void AttachHandPropPrefabLocal(ResourceName prefabName)
	{
		if (m_bTerminated || !IsPerformerAlive() || System.IsConsoleApp() || !GetGame() || !GetGame().InPlayMode())
			return;

		if (prefabName.IsEmpty())
			return;

		HideHandPropLocal();

		Animation anim = m_pPerformer.GetAnimation();
		if (!anim)
			return;

		string boneName = m_sHandPropBoneName;
		if (boneName.IsEmpty())
			boneName = "RightHandProp";

		TNodeId boneIdx = anim.GetBoneIndex(boneName);
		if (boneIdx < 0)
			boneIdx = anim.GetBoneIndex("RightHand");
		if (boneIdx < 0)
			return;

		Resource hRes = Resource.Load(prefabName);
		if (!hRes || !hRes.IsValid())
			return;

		m_pHandProp = GetGame().SpawnEntityPrefabLocal(hRes);
		if (!m_pHandProp)
			return;

		m_pPerformer.AddChild(m_pHandProp, boneIdx, EAddChildFlags.NONE);
		vector localMat[4];
		Math3D.MatrixIdentity4(localMat);
		m_pHandProp.SetLocalTransform(localMat);
	}

	protected void SpawnHandPropLocal()
	{
		if (m_bSuppressHandPropWithGround && m_bSuppressGroundProp)
			return;

		AttachHandPropPrefabLocal(m_sHandPropPrefab);
	}

	protected void SpawnHandProp2Local()
	{
		if (m_bSuppressHandPropWithGround && m_bSuppressGroundProp)
			return;

		AttachHandPropPrefabLocal(m_sHandPropPrefab2);
	}

	protected void SpawnHandProp3Local()
	{
		if (m_bSuppressHandPropWithGround && m_bSuppressGroundProp)
			return;

		AttachHandPropPrefabLocal(m_sHandPropPrefab3);
	}

	protected void HideHandPropLocal()
	{
		if (m_pHandProp)
		{
			if (m_pPerformer && !m_pPerformer.IsDeleted() && !m_pHandProp.IsDeleted())
				m_pPerformer.RemoveChild(m_pHandProp, true);

			if (!m_pHandProp.IsDeleted())
				SCR_EntityHelper.DeleteEntityAndChildren(m_pHandProp);
			m_pHandProp = null;
		}
	}

	protected void DestroyVisualPropsLocal()
	{
		ScriptCallQueue callQueue = GetSafeCallqueue();
		if (callQueue)
		{
			callQueue.Remove(SpawnGroundPropLocal);
			callQueue.Remove(SpawnHandPropLocal);
			callQueue.Remove(SpawnHandProp2Local);
			callQueue.Remove(SpawnHandProp3Local);
			callQueue.Remove(HideHandPropLocal);
		}

		if (m_pGroundProp)
		{
			if (!m_pGroundProp.IsDeleted())
				SCR_EntityHelper.DeleteEntityAndChildren(m_pGroundProp);
			m_pGroundProp = null;
		}

		HideHandPropLocal();
	}

	void ~MED82_TimedAnimationHelperCompartment()
	{
		m_bTerminated = true;
		DestroyVisualPropsLocal();

		ScriptCallQueue callQueue = GetSafeCallqueue();
		if (!callQueue)
			return;

		callQueue.Remove(OnDurationElapsed);
		callQueue.Remove(OnEntrySafetyTimeout);
		callQueue.Remove(OnExitFallback);
		callQueue.Remove(Terminate);
	}

	float GetCameraPitchDeg()
	{
		return m_fCameraPitchDeg;
	}

	bool HasCompleted()
	{
		return m_bCompleted;
	}

	ScriptInvokerVoid GetOnCompleted()
	{
		if (!m_OnCompleted)
			m_OnCompleted = new ScriptInvokerVoid();

		return m_OnCompleted;
	}
}
