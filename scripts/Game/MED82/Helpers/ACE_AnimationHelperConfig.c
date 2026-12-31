// Copyright (C) 2024 acemod
// Modified by 82nd Medical mod authors, 2026
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

// Compatibility shim: ACE Core ships base Configs/ACE/ACE_AnimationHelpers.conf with root class
// 'ACE_AnimationHelperConfig' (singular) while declaring 'ACE_AnimationHelpersConfig' (plural).
// Defining ACE_AnimationHelperConfig as a subclass of ACE_AnimationHelpersConfig prevents Enfusion
// from throwing "Unknown class 'ACE_AnimationHelperConfig'" when loading the patched config chain.
[BaseContainerProps(configRoot: true)]
class ACE_AnimationHelperConfig : ACE_AnimationHelpersConfig
{
}
