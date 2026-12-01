extern "C" {
#include "TypeDefs.h"

SETTINGS_T Settings{};
#ifdef TEST_DEFINE_PATHS
PATHS_T Paths{};
#endif

void TestSetDefaultEncoding(cpi_enc_t value) { Settings.DefaultEncoding = value; }
void TestSetResolveToUNCPaths(bool value) { Settings.ResolveToUNCPaths = value; }
void TestSetSettingsBridgeValues(void)
{
    Settings.DarkModeHiglightContrast = 37;
    Settings.DialogsLayoutRTL = true;
    Settings.MuteMessageBeep = true;
}
#ifndef TEST_SETTINGS_ACCESSORS_FROM_APP
int SettingsDarkModeHighlightContrast(void) { return Settings.DarkModeHiglightContrast; }
bool SettingsDialogsLayoutRTL(void) { return Settings.DialogsLayoutRTL; }
bool SettingsMuteMessageBeep(void) { return Settings.MuteMessageBeep; }
#endif
}
