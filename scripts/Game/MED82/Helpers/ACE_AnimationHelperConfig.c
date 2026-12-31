// 82nd Medical (MED82_Medical) - derived from / extending ACE Anvil
// Copyright (C) 2024 acemod
// Copyright (C) 2026 82nd Medical mod authors
// Modified by the 82nd Medical mod authors, 2026: Adds compatibility shim subclassing ACE_AnimationHelpersConfig for ACE_AnimationHelperConfig config root.
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

// Compatibility shim: ACE Core ships base Configs/ACE/ACE_AnimationHelpers.conf with root class
// 'ACE_AnimationHelperConfig' (singular) while declaring 'ACE_AnimationHelpersConfig' (plural).
// Defining ACE_AnimationHelperConfig as a subclass of ACE_AnimationHelpersConfig prevents Enfusion
// from throwing "Unknown class 'ACE_AnimationHelperConfig'" when loading the patched config chain.
[BaseContainerProps(configRoot: true)]
class ACE_AnimationHelperConfig : ACE_AnimationHelpersConfig
{
}
