#include "game/modding/modding_game.h"

#include <cstring>
#include <string>

#include "fabric/content/content.h"
#include "game/loc/loc.h"
#include "game/modding/modding_handles.h"

namespace detip::native::modding {

namespace {

// The languages of the game's texts, by the name of their folder. The first is the one a mod writes in when it does not
// say.
const std::vector<fabric::content::LanguageDecl>& Languages() {
  static const std::vector<fabric::content::LanguageDecl> languages = {
      {"englishus", "English (US)"},
      {"english", "English (UK)"},
      {"french", "French"},
      {"german", "German"},
      {"spanish", "Spanish (Spain)"},
      {"latamspanish", "Spanish (Latin America)"},
      {"italian", "Italian"},
      {"dutch", "Dutch"},
      {"japanese", "Japanese"},
      {"korean", "Korean"},
      {"tradchinese", "Chinese (Traditional)"},
  };
  return languages;
}

// The language the game shows, empty until it has chosen one.
std::string CurrentLanguage() {
  const char* const prefix = loc::locMainGetWorkspace().languagePrefix;
  const std::string code(prefix, strnlen(prefix, sizeof(loc::locMainGetWorkspace().languagePrefix)));
  for (const fabric::content::LanguageDecl& language : Languages()) {
    if (language.code == code) {
      return code;
    }
  }
  return {};
}

}  // namespace

void DeclareGame() {
  fabric::content::DeclareLanguages(Languages(), CurrentLanguage);
  DeclareHandles();
}

}  // namespace detip::native::modding
