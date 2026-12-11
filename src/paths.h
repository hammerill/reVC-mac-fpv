// Where the mod's files are.
//
// macOS: the plugin (libfpv-reVC.dylib) lives in GTA Vice City.app/Contents/
// Frameworks next to libfpv.dylib; its log, test triggers and screenshots go
// in Contents/Resources/libfpv, next to the folder the game runs in.
// Windows: everything is in the mod's own folder (modloader\libfpv), next to
// libfpv-VC.asi.
// Both are labelled libfpv, as libfpv's integration guide asks of every game.
// libfpv's settings are in its shared folder (fpvapi.cpp).
#pragma once

#include <string>

namespace paths {

std::string library_dir();      // where libfpv's library is (the folder this plugin was loaded from)
std::string data_dir();         // the mod's log, test triggers and shots (created on first use)
std::string legacy_data_dir();  // libfpv's settings before the shared folder

#if defined(__APPLE__)
std::string frameworks_dir();
std::string resources_dir();
#endif

}  // namespace paths
