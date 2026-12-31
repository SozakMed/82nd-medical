// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

sealed class MED82_MenuButtonHandler : ScriptedWidgetEventHandler
{
	protected string m_sButtonId;
	protected ref ScriptInvokerString m_OnClicked = new ScriptInvokerString();
	protected ref ScriptInvokerString m_OnFocused = new ScriptInvokerString();
	protected ref ScriptInvokerString m_OnFocusLostInvoker = new ScriptInvokerString();

	void MED82_MenuButtonHandler(string buttonId)
	{
		m_sButtonId = buttonId;
	}

	ScriptInvokerString GetOnClicked()
	{
		return m_OnClicked;
	}

	ScriptInvokerString GetOnFocused()
	{
		return m_OnFocused;
	}

	ScriptInvokerString GetOnFocusLost()
	{
		return m_OnFocusLostInvoker;
	}

	override bool OnClick(Widget w, int x, int y, int button)
	{
		if (button == 1)
			return false;

		m_OnClicked.Invoke(m_sButtonId);
		return true;
	}

	override bool OnFocus(Widget w, int x, int y)
	{
		m_OnFocused.Invoke(m_sButtonId);
		return false;
	}

	override bool OnFocusLost(Widget w, int x, int y)
	{
		m_OnFocusLostInvoker.Invoke(m_sButtonId);
		return false;
	}
}
