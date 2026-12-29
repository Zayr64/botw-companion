#pragma once

#include "LanguageCatalog.h"

#include <cstdlib>
#include <switch.h>

// The language of the app is the console's: Russian on a console in Russian, English on any other without a catalog.
inline LanguageCatalog::Locale ConsoleLanguage()
{
#ifdef BOTW_HOSTVIEW
    const char* tag = std::getenv("HOSTVIEW_LANGUAGE");
    return tag ? LanguageCatalog::Find(tag) : LanguageCatalog::English;
#else
    if (R_FAILED(setInitialize()))
        return LanguageCatalog::English;
    u64 code = 0;
    const Result result = setGetSystemLanguage(&code);
    setExit();
    char tag[9] = {};
    for (unsigned int i = 0; i < 8; ++i)
        tag[i] = static_cast<char>((code >> (i * 8)) & 0xFF);
    return R_SUCCEEDED(result) ? LanguageCatalog::Find(tag) : LanguageCatalog::English;
#endif
}
