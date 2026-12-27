struct NpcPlace
{
    const char* english;
    const char* russian;
    float x, z;
};

struct NpcQuest
{
    const char* english;
    const char* russian;
    bool giver;
};

struct NpcCard
{
    const char* nameEn;
    const char* nameRu;
    const char* fallbackEn;
    const char* fallbackRu;
    int firstPlace;
    int places;
    int firstQuest;
    int quests;
    bool traveler;
};

#include "../../local-data/include/NpcCardsData.inc"

constexpr int NpcCategories = 3;
constexpr int NpcDetailRows = 7;
CatalogSelection g_npcSelection;
bool g_npcQuests = false;
int g_npcDetailPage = 0;
CatalogFilter<NpcCard, NpcCategories> g_npcFilter;

const char* NpcName(const NpcCard& card)
{
    return Localization::IsRussian() ? card.nameRu : card.nameEn;
}

const std::vector<const NpcCard*>& AllNpcsInCategory(int category)
{
    static const auto categories = [] {
        std::vector<std::vector<const NpcCard*>> result(NpcCategories);
        for (const NpcCard& card : NpcCards)
        {
            result[0].push_back(&card);
            if (card.quests)
                result[1].push_back(&card);
            if (card.traveler)
                result[2].push_back(&card);
        }
        for (auto& items : result)
            std::stable_sort(items.begin(), items.end(), [](const NpcCard* left, const NpcCard* right) {
                return std::strcmp(NpcName(*left), NpcName(*right)) < 0;
            });
        return result;
    }();
    return categories[category];
}

const std::vector<const NpcCard*>& NpcsInCategory(int category)
{
    return g_npcFilter.query.empty() ? AllNpcsInCategory(category) : g_npcFilter.matches[category];
}

int NpcDetailPages(const NpcCard& card)
{
    const int count = g_npcQuests ? card.quests : card.places;
    return std::max(1, (count + NpcDetailRows - 1) / NpcDetailRows);
}

void NpcInput(u64 down, u64 held)
{
    const bool russian = Localization::IsRussian();
    std::string query;
    if (CatalogSearchInput(down, g_npcFilter.query, T(Msg::FindACharacter),
                           T(Msg::NameInEnglishOrRussian),
                           "HOSTVIEW_NPC_SEARCH", query))
    {
        g_npcFilter.Apply(query, g_npcSelection, AllNpcsInCategory, [](const NpcCard& card) {
            return std::pair{card.nameEn, card.nameRu};
        });
        g_npcDetailPage = 0;
#ifdef BOTW_HOSTVIEW
        std::printf("NPCSEARCH\t%s\t%zu\n", g_npcFilter.query.c_str(), NpcsInCategory(g_npcSelection.category).size());
#endif
        return;
    }
    const int category = g_npcSelection.category;
    const int cursor = g_npcSelection.cursor;
    CatalogInput(g_npcSelection, NpcCategories, static_cast<int>(NpcsInCategory(category).size()), down, held);
    if (category != g_npcSelection.category || cursor != g_npcSelection.cursor)
        g_npcDetailPage = 0;

    const auto& cards = NpcsInCategory(g_npcSelection.category);
    if (cards.empty())
        return;
    const NpcCard& card = *cards[g_npcSelection.cursor];
    if (down & HidNpadButton_Y)
    {
        g_npcQuests = !g_npcQuests;
        g_npcDetailPage = 0;
    }
    if (down & HidNpadButton_X)
        g_npcDetailPage = (g_npcDetailPage + 1) % NpcDetailPages(card);
    if (card.places && (down & HidNpadButton_A))
    {
        g_armorRequest = {NpcName(card), "romfs:/quest.png", {}, {}};
        for (int i = 0; i < card.places; ++i)
        {
            const NpcPlace& place = NpcPlaces[card.firstPlace + i];
            g_armorRequest.points.emplace_back(place.x, place.z);
            g_armorRequest.texts.emplace_back(russian ? place.russian : place.english);
        }
    }
}

void NpcsTab()
{
    const bool russian = Localization::IsRussian();
    constexpr Msg categories[] = {Msg::All, Msg::WithQuests, Msg::Travelers};
    const float left = 24, categoryY = HeaderH() + 14;
    float chipX = left;
    for (int i = 0; i < NpcCategories; ++i)
    {
        const std::string label = std::string(T(categories[i])) + "  " + Number(NpcsInCategory(i).size());
        const float width = Width(label, SmallText) + 22;
        const bool active = i == g_npcSelection.category;
        RoundRect(chipX, categoryY, width, 27, 13.5f, active ? ChipColor : PanelColor);
        Text(label, chipX + 11, categoryY + 19, SmallText, active ? Accent : TextDim);
        chipX += width + 7;
    }
    const float searchWidth = std::min(ScreenW - chipX - 24, ScreenW * 0.41f);
    CatalogSearchField(ScreenW - 24 - searchWidth, categoryY, searchWidth, g_npcFilter.query,
                       T(Msg::SearchByName));

    const auto& cards = NpcsInCategory(g_npcSelection.category);
    const float top = categoryY + 40, listWidth = ScreenW * 0.39f, rowHeight = 32;
    const float detailX = left + listWidth + 26, detailW = ScreenW - detailX - 24;
    Rect(left, top, listWidth, rowHeight * CatalogRows, PanelColor);
    Rect(detailX, top, detailW, ScreenH - FooterH - top - 22, PanelColor);
    for (int row = 0; row < CatalogRows && g_npcSelection.scroll + row < static_cast<int>(cards.size()); ++row)
    {
        const int index = g_npcSelection.scroll + row;
        const NpcCard& card = *cards[index];
        const bool selected = index == g_npcSelection.cursor;
        const float rowY = top + row * rowHeight;
        if (selected)
            Rect(left, rowY, listWidth, rowHeight, ChipColor);
        Text(Fit(NpcName(card), 0.40f, listWidth - 24), left + 12, rowY + 23, 0.40f,
             selected ? Accent : TextColor);
    }
    const std::string visibleCount = cards.empty() ? "0" : Number(g_npcSelection.cursor + 1) + "/" + Number(cards.size());
    Text(visibleCount, left + listWidth,
         top + rowHeight * CatalogRows + 21, SmallText, TextDim, ALIGN_RIGHT);

    if (cards.empty())
        Text(T(Msg::NoCharactersFound), detailX + 18, top + 36, 0.46f, TextColor);
    const NpcCard* selected = cards.empty() ? nullptr : cards[g_npcSelection.cursor];
    int pages = 1;
    if (selected)
    {
        const NpcCard& card = *selected;
        const float x = detailX + 18, width = detailW - 36;
        float y = top + 36;
        for (const std::string& line : Wrap(NpcName(card), 0.57f, width))
        {
            Text(line, x, y, 0.57f, TextColor);
            y += 28;
        }

        const std::string where = (T(Msg::WhereToFind)) +
            (card.places ? "  " + Number(card.places) : std::string());
        const std::string quests = (T(Msg::Quests)) + Number(card.quests);
        const float next = Text(where, x, y + 7, SmallText, g_npcQuests ? TextDim : Accent);
        Text(quests, next + 23, y + 7, SmallText, g_npcQuests ? Accent : TextDim);
        y += 36;

        const int count = g_npcQuests ? card.quests : card.places;
        const int first = g_npcDetailPage * NpcDetailRows;
        const int end = std::min(count, first + NpcDetailRows);
        if (!count)
        {
            const char* fallback = g_npcQuests ? (T(Msg::NoLinkedQuests))
                                              : (russian ? card.fallbackRu : card.fallbackEn);
            for (const std::string& line : Wrap(fallback, 0.40f, width))
            {
                Text(line, x, y, 0.40f, TextColor);
                y += 21;
            }
        }
        for (int i = first; i < end; ++i)
        {
            std::string line;
            if (g_npcQuests)
            {
                const NpcQuest& quest = NpcQuests[card.firstQuest + i];
                line = quest.giver ? (T(Msg::Starts)) : (T(Msg::Linked));
                line += russian ? quest.russian : quest.english;
            }
            else
            {
                const NpcPlace& place = NpcPlaces[card.firstPlace + i];
                line = russian ? place.russian : place.english;
            }
            for (const std::string& part : Wrap(line, 0.40f, width))
            {
                Text(part, x, y, 0.40f, TextColor);
                y += 20;
            }
            y += 4;
        }
        if (card.traveler && !g_npcQuests && card.places)
            Text(T(Msg::TheseAreRoutePointsOrStops),
                 x, y + 5, SmallText, TextDim);
        pages = NpcDetailPages(card);
        if (pages > 1)
            Text(Number(g_npcDetailPage + 1) + "/" + Number(pages), detailX + detailW - 18,
                 ScreenH - FooterH - 34, SmallText, TextDim, ALIGN_RIGHT);
    }

    Rect(0, ScreenH - FooterH, ScreenW, FooterH, BarColor);
    Rect(0, ScreenH - FooterH, ScreenW, 1, Hairline);
    auto hints = CompanionNavigationHints();
    hints.insert(hints.end(), {{"Up/Down", T(Msg::Select), 2},
                               {"Left/Right", T(Msg::Page), 0},
                               {"ZL ZR", T(Msg::Filter), 2}});
    if (!g_npcFilter.query.empty())
        hints.push_back({"B", T(Msg::Clear), 2});
    if (selected)
        hints.push_back({"Y", g_npcQuests ? (T(Msg::Places)) : (T(Msg::QuestsLabel)), 1});
    if (pages > 1)
        hints.push_back({"X", T(Msg::More), 1});
    if (selected && selected->places)
        hints.push_back({"A", T(Msg::OnMap), 1});
    hints.push_back({"+", T(Msg::Exit), 0});
    DrawHints(std::move(hints));
}
