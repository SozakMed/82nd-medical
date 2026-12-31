// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_Info")]
sealed class MED82_GM_InspectVitalsContextAction : SCR_SelectedEntitiesContextAction
{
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

		string summary = MED82_GMToolsHelper.BuildVitalsSummaryString(character);
		Print(summary, LogLevel.NORMAL);

		MED82_PatientMonitorMenu.OpenForPatient(character);
		SCR_NotificationsComponent.SendLocal(ENotification.MED82_GM_INSPECT_OPENED);
	}
}
