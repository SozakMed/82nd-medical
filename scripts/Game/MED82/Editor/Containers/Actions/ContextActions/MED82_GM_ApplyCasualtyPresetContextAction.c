// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_Info")]
sealed class MED82_GM_ApplyCasualtyPresetContextAction : SCR_SelectedEntitiesContextAction
{
	[Attribute(defvalue: MED82_EGMTrainingPreset.TENSION_PNEUMO.ToString(), desc: "Casualty preset", uiwidget: UIWidgets.ComboBox, enums: ParamEnumArray.FromEnum(MED82_EGMTrainingPreset))]
	protected MED82_EGMTrainingPreset m_ePreset;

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

		MED82_GMToolsHelper.ApplyTrainingPreset(character, m_ePreset);
	}
}
