// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_Info")]
sealed class MED82_GM_SetBloodStateContextAction : SCR_SelectedEntitiesContextAction
{
	[Attribute(defvalue: "false", desc: "Set an exact blood volume")]
	protected bool m_bSetBloodVolume;

	[Attribute(defvalue: "0.50", desc: "Target blood volume (0.05 to 1.0)", params: "0.05 1")]
	protected float m_fTargetBloodVolumeScaled;

	override bool CanBeShown(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition, int flags)
	{
		if (!super.CanBeShown(selectedEntity, cursorWorldPosition, flags))
			return false;

		return SCR_EditableCharacterComponent.Cast(selectedEntity) != null;
	}

	override bool CanBePerformed(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition, int flags)
	{
		if (!super.CanBePerformed(selectedEntity, cursorWorldPosition, flags))
			return false;

		return MED82_GMToolsHelper.ResolveAliveCharacter(selectedEntity) != null;
	}

	override void Perform(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition)
	{
		super.Perform(selectedEntity, cursorWorldPosition);

		SCR_ChimeraCharacter character = MED82_GMToolsHelper.ResolveAliveCharacter(selectedEntity);
		if (!character)
			return;

		if (m_bSetBloodVolume)
			MED82_GMToolsHelper.SetBloodVolumeScaled(character, m_fTargetBloodVolumeScaled);
	}
}
