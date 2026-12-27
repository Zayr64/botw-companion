struct WildlifeText
{
    const char* name;
    const char* habitat;
    const char* loot;
};

struct WildlifeCard
{
    int category;
    const char* actor;
    WildlifeText english;
    WildlifeText russian;
};

constexpr WildlifeCard WildlifeCards[] = {
#include "../../local-data/include/WildlifeCardsData.inc"
};
constexpr int WildlifeCategories = 4;
static_assert(sizeof(WildlifeCards) / sizeof(*WildlifeCards) == 83, "The Compendium contains 83 creatures");

CatalogSelection g_wildlifeSelection;
CatalogFilter<WildlifeCard, WildlifeCategories> g_wildlifeFilter;

const WildlifeText& WildlifeLabels(const WildlifeCard& card)
{
    return Localization::IsRussian() ? card.russian : card.english;
}

const std::vector<const WildlifeCard*>& AllWildlifeInCategory(int category)
{
    static const auto categories = [] {
        std::vector<std::vector<const WildlifeCard*>> result(WildlifeCategories);
        for (const WildlifeCard& card : WildlifeCards)
            result[card.category].push_back(&card);
        for (auto& items : result)
            std::stable_sort(items.begin(), items.end(), [](const WildlifeCard* left, const WildlifeCard* right) {
                return std::strcmp(WildlifeLabels(*left).name, WildlifeLabels(*right).name) < 0;
            });
        return result;
    }();
    return categories[category];
}

const std::vector<const WildlifeCard*>& WildlifeInCategory(int category)
{
    return g_wildlifeFilter.query.empty() ? AllWildlifeInCategory(category) : g_wildlifeFilter.matches[category];
}

void WildlifeInput(u64 down, u64 held)
{
    std::string query;
    if (CatalogSearchInput(down, g_wildlifeFilter.query, T(Msg::FindACreature),
                           T(Msg::NameInEnglishOrRussianLabel),
                           "HOSTVIEW_WILDLIFE_SEARCH", query))
    {
        g_wildlifeFilter.Apply(query, g_wildlifeSelection, AllWildlifeInCategory, [](const WildlifeCard& card) {
            return std::pair{card.english.name, card.russian.name};
        }, true);
#ifdef BOTW_HOSTVIEW
        std::printf("WILDLIFESEARCH\t%s\t%d\t%zu\n", g_wildlifeFilter.query.c_str(), g_wildlifeSelection.category,
                    WildlifeInCategory(g_wildlifeSelection.category).size());
#endif
        return;
    }
    CatalogInput(g_wildlifeSelection, WildlifeCategories,
                 static_cast<int>(WildlifeInCategory(g_wildlifeSelection.category).size()), down, held);
}

void WildlifeTab()
{
    constexpr Msg categories[] = {Msg::Animals, Msg::Birds, Msg::AquaticLife, Msg::InsectsAndSmallCreatures};
    const float left = 24, categoryY = HeaderH() + 14;
    float chipX = left;
    for (int i = 0; i < WildlifeCategories; ++i)
    {
        const std::string label = std::string(T(categories[i])) + "  " + Number(WildlifeInCategory(i).size());
        const float width = Width(label, SmallText) + 22;
        const bool active = i == g_wildlifeSelection.category;
        RoundRect(chipX, categoryY, width, 27, 13.5f, active ? ChipColor : PanelColor);
        Text(label, chipX + 11, categoryY + 19, SmallText, active ? Accent : TextDim);
        chipX += width + 7;
    }

    const auto& cards = WildlifeInCategory(g_wildlifeSelection.category);
    const float top = categoryY + 72, listWidth = ScreenW * 0.39f, rowHeight = 32;
    const float detailX = left + listWidth + 26, detailW = ScreenW - detailX - 24;
    CatalogSearchField(left, categoryY + 34, listWidth, g_wildlifeFilter.query,
                       T(Msg::SearchByNameLabel));
    Rect(left, top, listWidth, rowHeight * CatalogRows, PanelColor);
    Rect(detailX, top, detailW, ScreenH - FooterH - top - 22, PanelColor);
    if (cards.empty())
    {
        Text(T(Msg::NoCreaturesFound), detailX + 18, top + 36, 0.46f, TextColor);
        CatalogFooter(false, !g_wildlifeFilter.query.empty());
        return;
    }
    for (int row = 0; row < CatalogRows && g_wildlifeSelection.scroll + row < static_cast<int>(cards.size()); ++row)
    {
        const int index = g_wildlifeSelection.scroll + row;
        const bool selected = index == g_wildlifeSelection.cursor;
        const float y = top + row * rowHeight;
        if (selected)
            Rect(left, y, listWidth, rowHeight, ChipColor);
        Icons::Wildlife(cards[index]->actor, left + 10, y + 4, 24);
        Text(Fit(WildlifeLabels(*cards[index]).name, 0.40f, listWidth - 54),
             left + 42, y + 23, 0.40f, selected ? Accent : TextColor);
    }

    const WildlifeCard& card = *cards[g_wildlifeSelection.cursor];
    const WildlifeText& details = WildlifeLabels(card);
    const float x = detailX + 18, width = detailW - 36;
    float y = top + 37;
    Icons::Wildlife(card.actor, x, top + 14, 52);
    for (const std::string& line : Wrap(details.name, 0.57f, width - 66))
    {
        Text(line, x + 66, y, 0.57f, TextColor);
        y += 28;
    }
    y = std::max(y, top + 67);
    const auto field = [&](const char* title, const char* value) {
        y += 12;
        Text(title, x, y, SmallText, Accent);
        y += 25;
        for (const std::string& line : Wrap(value, 0.41f, width))
        {
            Text(line, x, y, 0.41f, TextColor);
            y += 22;
        }
    };
    field(T(Msg::Habitat), details.habitat);
    if (card.category >= 2)
        field(T(Msg::Catch), details.loot);
    else
        field(T(Msg::Loot), details.loot);

    Text(Number(g_wildlifeSelection.cursor + 1) + "/" + Number(cards.size()),
         left + listWidth, top + rowHeight * CatalogRows + 21, SmallText, TextDim, ALIGN_RIGHT);
    CatalogFooter(false, !g_wildlifeFilter.query.empty());
}
