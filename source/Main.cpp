#include <fstream>
#include <algorithm>
#include <cstdio>
#include <cstdint>
#include <iostream>
#include <iomanip>
#include <stdlib.h>
#include <stdio.h>
#include <vector>
#include <thread>
#include <chrono>
#include <dirent.h>

#include <switch.h>

#include "SavefileIO.h"
#include "Graphics/InitGL.h"
#include "Graphics/Font.h"
#include "Graphics/ShapeBatch.h"
#include "ButtonPair.h"
#include "Map.h"
#include "MaterialLayer.h"
#include "Accounts.h"
#include "Dialog.h"
#include "Legend.h"
#include "ConsoleLanguage.h"
#include "Localization.h"
#include "Log.h"
#include "Measure.h"
#ifdef BOTW_COMPANION
#include "CompendiumSection.h"
#include "ImageViewer.h"
#endif
#include "MapObject.hpp"
#include "Settings.h"
#include "SwitchStyle.h"
#include "ManualProgress.h"
#include "LegacyKorokMigration.h"
#include "Ui.h"

bool openGLInitialized = false;
bool romfsInitialized = false;
bool socketInitialized = false;
int s_nxlinkSock = -1;
bool cleanupComplete = false;
bool preserveFutureSettings = false;

static SettingsIO::Settings GetCurrentSettings()
{
    SettingsIO::Settings settings;
    settings.cameraX = Map::m_CameraPosition.x;
    settings.cameraY = Map::m_CameraPosition.y;
    settings.zoom = Map::m_Zoom;
    settings.legendOpen = Map::m_Legend->m_IsOpen;
    for (int i = 0; i < IconButton::ButtonTypes::Count; ++i)
        settings.visible[SettingsIO::CategoryIndex(i)] = Map::m_Legend->m_Show[i];
    return settings;
}

static bool SaveSettings()
{
    if (preserveFutureSettings)
        return false;
    std::ofstream file("sdmc:/switch/botw-unexplored/settings.txt");
    return file.is_open() && SettingsIO::Save(file, GetCurrentSettings());
}

static bool SaveManualProgress()
{
    if (!ManualProgress::CanPersist())
        return false;
    const bool saved = ManualProgress::Flush();
    if (!ManualProgress::LastMessage().empty())
        Log(ManualProgress::LastMessage());
    return saved;
}

static void MigrateLegacyKorokProgress()
{
    if (!SavefileIO::GameIsRunning || Map::m_Koroks == nullptr || !ManualProgress::CanPersist())
        return;

    std::ifstream legacyFile("sdmc:/switch/botw-unexplored/koroks.txt");
    if (!legacyFile.is_open())
        return;

    std::vector<bool> legacyFound;
    if (!LegacyKorokMigration::Parse(legacyFile, Data::KoroksCount, legacyFound))
    {
        Log("Ignoring malformed legacy Korok progress file");
        return;
    }

    const ManualProgress::Context context = {SavefileIO::AccountUid1, SavefileIO::AccountUid2, Map::m_LoadMasterMode};
    const ManualProgress::State previousState = ManualProgress::CaptureState();
    for (int i = 0; i < Data::KoroksCount; ++i)
    {
        if (!legacyFound[i])
            continue;
        if (!ManualProgress::IsMarkedFound(context, Data::ObjectType::Korok, Data::Koroks[i].hash) &&
            !ManualProgress::MarkFound(context, Data::ObjectType::Korok, Data::Koroks[i].hash))
        {
            ManualProgress::RestoreState(previousState);
            Log("Failed to prepare legacy Korok progress migration");
            return;
        }
    }

    if (!SaveManualProgress())
    {
        ManualProgress::RestoreState(previousState);
        Log("Failed to migrate legacy Korok progress");
        return;
    }

    for (int i = 0; i < Data::KoroksCount; ++i)
        if (legacyFound[i])
            Map::m_Koroks[i].m_Found = true;

    if (std::remove("sdmc:/switch/botw-unexplored/koroks.txt") == 0)
    {
        Log("Migrated legacy Korok progress");
    }
    else
        Log("Migrated legacy Korok progress but could not remove legacy file");
}

#ifdef BOTW_COMPANION
// The photo full screen and the dialogs about the save are over everything, without sections.
static bool OverTheSections()
{
    return Map::m_ImageViewer->IsOpen() || Map::m_NoSavefileDialog->m_IsOpen || Map::m_GameRunningDialog->m_IsOpen;
}
#endif

static void ApplySettings(const SettingsIO::Settings& settings)
{
    Map::m_CameraPosition.x = std::max(-4250.0f, std::min(4250.0f, settings.cameraX));
    Map::m_CameraPosition.y = std::max(-1750.0f, std::min(2250.0f, settings.cameraY));
    Map::m_CursorPosition = Map::m_CameraPosition;
    Map::m_Zoom = std::max(0.1f, std::min(10.0f, settings.zoom));
    Map::m_Legend->m_IsOpen = settings.legendOpen;
    for (int i = 0; i < IconButton::ButtonTypes::Count; ++i)
        Map::m_Legend->m_Buttons[i]->Click(Map::m_Legend, settings.visible[SettingsIO::CategoryIndex(i)]);
}

static void deinitNxLink()
{
    if (s_nxlinkSock >= 0)
    {
        close(s_nxlinkSock);
        s_nxlinkSock = -1;
    }
}

void cleanUp()
{
    if (cleanupComplete)
        return;
    cleanupComplete = true;

    // Save settings
    if (!SavefileIO::DirectoryExists("sdmc:/switch/botw-unexplored"))
        mkdir("sdmc:/switch/botw-unexplored", 0777);

    if (preserveFutureSettings)
        Log("Preserved future settings file");
    else if (Map::m_Legend != nullptr && SaveSettings())
        Log("Saved settings");
    else
        Log("Failed top open settings file (cleanUp())");

    if (!ManualProgress::CanPersist())
        Log("Preserved manual progress file (unsupported version or read error)");
    else if (!ManualProgress::IsDirty())
        Log("Manual progress unchanged at shutdown");
    else
        SaveManualProgress();

    Log("SHUTDOWN: map cleanup begin");
    Map::Destroy();
    Log("SHUTDOWN: map cleanup complete");

    // Cleanup
    Log("SHUTDOWN: romfs cleanup begin");
    if (romfsInitialized)
    {
        romfsExit();
        romfsInitialized = false;
    }
    Log("SHUTDOWN: EGL cleanup begin");

    // Deinitialize EGL
    if (openGLInitialized)
    {
        deinitEgl();
        openGLInitialized = false;
    }
    Log("SHUTDOWN: EGL cleanup complete");

    // Deinitialize network
    deinitNxLink();
    if (socketInitialized)
    {
        socketExit();
        socketInitialized = false;
    }
}

#ifdef BOTW_COMPANION
// The language menu (ZL + ZR + Y on the map; by sklart): for who wants another language than the console's. It is in the
// README and not in the footer, as almost nobody needs it (the user, 29/12).
namespace
{
    using MenuText = Localization::Text; // Text alone is also a class here
    constexpr const char* LanguageFile = "sdmc:/switch/botw-companion/language.txt";

    // The menu's rows: the console's language, then those of the catalog
    Localization::Language LanguageOfRow(int row)
    {
        return row == 0 ? Localization::System : static_cast<Localization::Language>(row - 1);
    }

    void DrawLanguageMenu(int selected, bool failed)
    {
        const int rows = static_cast<int>(LanguageCatalog::Count()) + 1;
        const int first = std::max(0, std::min(selected - 1, rows - 3)); // three at a time
        const float rowTop = 75.0f, rowStep = 58.0f;
        ShapeBatch& shapes = Ui::Shapes();
        shapes.AddRect(-340, -230, 340, 230, SwitchStyle::Panel);
        SwitchStyle::PanelFrame(shapes, -340, -230, 340, 230, 7);
        const float y = rowTop - (selected - first) * rowStep;
        shapes.AddRect(-300, y - 16, 300, y + 34, SwitchStyle::RowOn);
        SwitchStyle::SelectionFrame(shapes, -300, y - 16, 300, y + 34, 3, Ui::Frame(), glm::vec3(SwitchStyle::Panel), 0, 2);
        Ui::FlushShapes();

        glm::mat4 still(1.0f);
        Font& font = Map::m_Font;
        glm::mat4* const view = font.m_ViewMatrix;
        glm::mat4* const projection = font.m_ProjectionMatrix;
        font.m_ViewMatrix = &still;
        font.m_ProjectionMatrix = Ui::Projection();
        font.BeginBatch();
        Ui::Text(Localization::Get(MenuText::LanguageTitle), {0, 177}, 0.60f, SwitchStyle::Gold, ALIGN_CENTER);
        Ui::Text(Localization::Format("map.activeLanguage", {{"language", LanguageCatalog::Info(Localization::ActiveLanguage()).name}}),
                 {0, 130}, 0.40f, SwitchStyle::TextColor, ALIGN_CENTER);
        for (int row = first; row < std::min(first + 3, rows); ++row)
        {
            const Localization::Language language = LanguageOfRow(row);
            std::string label = language == Localization::System ? Localization::Get(MenuText::LanguageSystem)
                                                                 : LanguageCatalog::Info(language).name;
            if (language == Localization::Preference())
                label += "  *";
            Ui::Text(label, {0, rowTop - (row - first) * rowStep}, 0.48f, SwitchStyle::TextColor, ALIGN_CENTER);
        }
        Ui::Text(Localization::Get(MenuText::LanguageRestart), {0, -115}, 0.40f, SwitchStyle::TextDim, ALIGN_CENTER);
        Ui::Text(Localization::Get(failed ? MenuText::LanguageSaveFailed : MenuText::LanguageControls), {0, -177}, 0.40f,
                 failed ? SwitchStyle::Warn : SwitchStyle::TextColor, ALIGN_CENTER);
        font.RenderBatch();
        font.m_ViewMatrix = view;
        font.m_ProjectionMatrix = projection;
    }
}
#endif

int main()
{
    LogInit();
    Measure::Start();
    Log("START: main");
#ifdef BOTW_COMPANION
    Localization::Initialize(ConsoleLanguage(), LanguageFile);
#else
    Localization::Initialize(ConsoleLanguage());
#endif
    Log(std::string("Language: ") + LanguageCatalog::Info(Localization::ActiveLanguage()).tag);

    // To be able to run memory cleanup when the app closes
    if (R_FAILED(appletLockExit()))
        Log("appletLockExit() failed");
    Log("START: applet lock complete");

    // Setup NXLink
    if (R_SUCCEEDED(socketInitializeDefault()))
    {
        socketInitialized = true;
        s_nxlinkSock = nxlinkStdio();
    }
    else
        Log("socketInitializeDefault() failed");
    Log("START: network complete");

    // Init romfs
    if (R_FAILED(romfsInit()))
        Log("romfsInit() failed");
    else
        romfsInitialized = true;
    Log("START: RomFS complete");
    Measure::Step("romfs");

    // Configure our supported input layout: a single player with standard controller styles
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);

    // OpenGL
    // Initialize EGL on the default window
    openGLInitialized = initEgl(nwindowGetDefault());
    if (!openGLInitialized)
    {
        Log("OpenGL Failed to initialize");
        cleanUp();
        appletUnlockExit();
        return EXIT_FAILURE;
    }
    Log("START: EGL complete");

    // Load OpenGL routines using glad
    gladLoadGL();
    Log("START: GL loader complete");
    Measure::Step("EGL and GL");

    // OpenGL config
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Initialize the default gamepad (which reads handheld mode inputs as well as the first connected controller)
    PadState pad;
    padInitializeDefault(&pad);

#ifdef BOTW_COMPANION
    // The panels of the map start under the header of the sections (the legend lays its cells out when it is made).
    Ui::SetTopInset(CompendiumSection::HeaderHeight());
#endif
    if (!Map::Init())
    {
        Log("START: map initialization failed");
        cleanUp();
        appletUnlockExit();
        return EXIT_FAILURE;
    }
    Map::m_Pad = &pad;
    Measure::Step("map, icons and font");
#ifdef BOTW_COMPANION
    // The single app (26/11): the map is the first section, the Compendium's tabs the others. Their header is on top.
    CompendiumSection::Init(Map::m_Font);
    // It opens on the map (0.2.13, asked by the user); from 0.1.7 to 0.2.12 on the section it was closed
    // on, from sdmc:/switch/botw-companion/settings.txt, which is no longer read nor written.
    int section = 0;
    int cameFrom = 0; // the tab that sent the map somewhere
#endif

    // Load settings if they exist. Legacy settings are immediately rewritten in the versioned format.
    std::ifstream settingsFile("sdmc:/switch/botw-unexplored/settings.txt");
    if (settingsFile.is_open())
    {
        SettingsIO::Settings settings;
        const SettingsIO::LoadResult result = SettingsIO::Load(settingsFile, settings);
        if (result == SettingsIO::LoadResult::Current || result == SettingsIO::LoadResult::Legacy)
        {
            ApplySettings(settings);
            if (result == SettingsIO::LoadResult::Legacy && !SaveSettings())
                Log("Failed to migrate legacy settings");
        }
        else if (result == SettingsIO::LoadResult::FutureVersion)
        {
            preserveFutureSettings = true;
            Log("Settings file uses an unsupported future version");
        }
        else if (result == SettingsIO::LoadResult::Invalid)
            Log("Ignoring invalid settings file");
    }
    else
    {
        Log("Failed to open settings file");
    }

    settingsFile.close();

    ManualProgress::LoadFile();
    Log(ManualProgress::LastMessage());

#ifdef BOTW_COMPANION
    bool languageMenu = false, languageFailed = false;
    int languageRow = 0;
#endif
    bool hasDoneFirstDraw = false;
    bool hasLoadedSave = false;

    while (appletMainLoop())
    {
        // Scan the gamepad. This should be done once for each frame
        padUpdate(&pad);

        u64 buttonsDown = padGetButtonsDown(&pad);

        if (buttonsDown & HidNpadButton_Plus)
            break;

        if (Map::m_ShouldExit)
            break;

        const glm::vec4& around = SwitchStyle::Background; // around the map
        glClearColor(around.r, around.g, around.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

#ifdef BOTW_COMPANION
        Ui::Tick(); // the toast's clock, on every section
        const bool fullScreen = OverTheSections();
        const u64 triggers = HidNpadButton_ZL | HidNpadButton_ZR;
        const u64 held = padGetButtons(&pad);
        bool menuFrame = languageMenu; // the press that closes it is not the map's
        if (languageMenu)
        {
            const int rows = static_cast<int>(LanguageCatalog::Count()) + 1;
            if (buttonsDown & HidNpadButton_Up)
                languageRow = (languageRow + rows - 1) % rows;
            if (buttonsDown & HidNpadButton_Down)
                languageRow = (languageRow + 1) % rows;
            if (buttonsDown & HidNpadButton_B)
                languageMenu = false;
            else if (buttonsDown & HidNpadButton_A)
            {
                languageFailed = !Localization::SavePreference(LanguageOfRow(languageRow), LanguageFile);
                languageMenu = languageFailed;
                if (!languageFailed)
                    Ui::Toast(Localization::Get(MenuText::LanguageSaved));
            }
        }
        else if (section == 0 && !fullScreen && hasLoadedSave && (held & triggers) == triggers && (buttonsDown & HidNpadButton_Y))
        {
            languageMenu = menuFrame = true;
            languageFailed = false;
            languageRow = Localization::Preference() == Localization::System ? 0 : static_cast<int>(Localization::Preference()) + 1;
        }
        if (menuFrame)
        {
            DrawLanguageMenu(languageRow, languageFailed);
            eglSwapBuffers(s_display, s_surface);
            continue;
        }
        buttonsDown = ButtonPair::Presses(buttonsDown, held, triggers);
        if (!fullScreen)
        {
            const int before = section;
            section = CompendiumSection::Switch(section, buttonsDown);
            if (section != before)
                Map::ForgetTrip(); // 0.2.17: B on the map goes back to the tab only while coming from it
        }
        // "-" reads everything again: on the map the map does it, and the tabs read when they are shown next.
        if (!fullScreen && (buttonsDown & HidNpadButton_Minus))
        {
            CompendiumSection::Reload(section);
            if (section != 0)
                Map::Sync();
        }
        if (section == 0 || fullScreen)
        {
            Map::Update();
            Map::Render();
        }
        if (!fullScreen)
        {
            glm::vec3 mapDot(0.0f);
            bool mapHasDot = false;
            std::string mapSource, mapSourceBrief;
            if (SavefileIO::LoadedSavefile)
            {
                mapSourceBrief = Map::SourceText(mapDot, mapHasDot, true);
                mapSource = Map::SourceText(mapDot, mapHasDot);
            }
            else if (!hasLoadedSave)
                mapSource = mapSourceBrief = Localization::Get(Localization::Text::ReadingSave); // the first frames
            // The map's toast over a tab too ("-" there, or the first read with the app opened on a tab)
            std::string toast;
            bool toastWarning = false;
            if (section != 0 && Ui::CurrentToast(toast, toastWarning))
                CompendiumSection::Toast(toast, toastWarning);
            CompendiumSection::Frame(section, buttonsDown, padGetButtons(&pad), mapSource, mapSourceBrief, mapDot, mapHasDot);
            // A on a piece of the armor view: to the map, where it is got
            CompendiumSection::ArmorRequest armor;
            if (CompendiumSection::TakeArmorRequest(armor))
            {
                cameFrom = section;
                section = 0;
                Map::ShowArmor(armor.name, armor.picture, armor.points, armor.texts);
            }
            // A on EXP: where the enemy selected is (0.2.17)
            CompendiumSection::BossRequest bosses;
            const bool bossesAsked = CompendiumSection::TakeBossRequest(bosses);
            if (bossesAsked && bosses.bosses.empty())
                Ui::Toast(bosses.none, true);
            else if (bossesAsked)
            {
                std::vector<Map::Boss> list;
                for (const CompendiumSection::BossRequest::Boss& b : bosses.bosses)
                    list.push_back({b.actor, b.name, b.amount, b.picture});
                cameFrom = section;
                section = 0;
                Map::ShowBosses(list, bosses.first);
            }
            // A on a material of the Reserve: to the map, with its places alone (0.2.15)
            CompendiumSection::MaterialRequest material;
            if (CompendiumSection::TakeMaterialRequest(material))
            {
                cameFrom = section;
                section = 0;
                Map::ShowMaterial(material.item, material.name, material.amount, material.picture);
            }
            // Y there: the areas with the most of what is missing (0.2.16)
            std::vector<CompendiumSection::MaterialRequest> missing;
            if (CompendiumSection::TakeAreasRequest(missing))
            {
                std::vector<MaterialLayer::Material> materials;
                for (const CompendiumSection::MaterialRequest& m : missing)
                    materials.push_back({m.item, m.name, m.amount, m.picture});
                cameFrom = section;
                section = 0;
                Map::ShowAreas(materials);
            }
            // B on the map after any of these: back to the tab, where it was (0.2.17)
            if (Map::TakeTripBack())
                section = cameFrom;
        }
#else
        // Update
        Map::Update();

        // // Render
        Map::Render();
#endif

        if (hasDoneFirstDraw && !hasLoadedSave)
        {
            hasLoadedSave = true;
            // With the game running behind the app, its own progress (and mode) is read from memory.
            Measure::Step("first frame");
            const bool loadSucceeded = SavefileIO::LoadGamesave(false, false, true);
            Log("LoadGamesave() status:", loadSucceeded ? "true" : "false");
            Measure::Step("save or game read");
            if (loadSucceeded)
            {
                Map::m_LoadMasterMode = SavefileIO::MasterModeFileLoaded;
                Map::UpdateMapObjects();
                if (SavefileIO::GameIsRunning && !SavefileIO::LiveSynced)
                    Ui::Toast(Localization::Get(Localization::Text::ToastSyncFailed) + ": " +
                              Localization::LiveError(SavefileIO::CurrentState.liveMessage), true);
                MigrateLegacyKorokProgress();
            }
            Measure::Step("map objects");

        }

        eglSwapBuffers(s_display, s_surface);
#ifdef BOTW_COMPANION
        // Not with a dialog about the save that may have opened in this very frame: a tab would read it too.
        CompendiumSection::AfterFrame(OverTheSections() ? 0 : section);
#endif

#ifdef BOTW_DEBUG_GL
        GLenum err;
        while ((err = glGetError()) != GL_NO_ERROR)
            Log("OpenGL error", (int)err);
#endif

        hasDoneFirstDraw = true;
    }

    Measure::Step("exit");
    Log("Exiting...");
#ifdef BOTW_COMPANION
    CompendiumSection::Destroy();
#endif

    cleanUp();

    appletUnlockExit(); // Exit the app

    return EXIT_SUCCESS;
}
