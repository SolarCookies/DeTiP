#pragma once

// app_install, native only: the class getters, serialisers and function address tables the guest's image holds from
// its start, handed to the native tables before the game's main runs (app_install.cpp).

namespace detip::native::app {

// Every module's Install function, then the getters of the object classes whose modules have none yet. Called once,
// before main_ReleaseNotOptBuild.
void appInstallNativeTables();

// The instance serialisers of the object classes whose modules install none of their own yet
// (app_install_serialisers.cpp). Part of appInstallNativeTables.
void appInstallClassSerialisers();

}  // namespace detip::native::app
