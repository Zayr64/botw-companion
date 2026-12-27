struct TreasureCard
{
    uint32_t actor; // Zero for the chest entry, whose chests already have their own map cards.
    const char* nameEn;
    const char* nameRu;
    const char* areasEn;
    const char* areasRu;
    int places;
};

struct TreasureReward
{
    int group;
    const char* nameEn;
    const char* nameRu;
};

#include "../../local-data/include/TreasureCardsData.inc"

constexpr int TreasureCount = sizeof(TreasureCards) / sizeof(*TreasureCards);
constexpr int ChestLootGroups = 6;
constexpr int ChestLootPageSize = 8;
constexpr int AllChestLoot = ChestLootGroups + TreasureCount - 1;
constexpr const char* DepositIcons[] = {"Item_Ore_H", "Item_Ore_A", "Item_Ore_G"};
static_assert(TreasureCount == 4, "The Compendium contains four treasure entries");

int g_treasure = 0;
int g_chestLootGroup = 0;
int g_chestLootPage = 0;
CatalogFilter<TreasureReward, TreasureCount> g_treasureFilter;

const char* TreasureName(const TreasureCard& card)
{
    return Localization::IsRussian() ? card.nameRu : card.nameEn;
}

const char* TreasureLootName(const TreasureReward& reward)
{
    return Localization::IsRussian() ? reward.nameRu : reward.nameEn;
}

const std::vector<const TreasureReward*>& TreasureLoot(int group)
{
    static const auto groups = [] {
        std::vector<std::vector<const TreasureReward*>> result(AllChestLoot + 1);
        for (const TreasureReward& reward : TreasureRewards)
        {
            result[reward.group].push_back(&reward);
            if (reward.group < ChestLootGroups)
                result[AllChestLoot].push_back(&reward);
        }
        for (auto& items : result)
            std::stable_sort(items.begin(), items.end(), [](const TreasureReward* left, const TreasureReward* right) {
                return std::strcmp(TreasureLootName(*left), TreasureLootName(*right)) < 0;
            });
        return result;
    }();
    return groups[group];
}

const std::vector<const TreasureReward*>& TreasureLootForSource(int source)
{
    return TreasureLoot(source == 0 ? AllChestLoot : ChestLootGroups + source - 1);
}

const std::vector<const TreasureReward*>& CurrentTreasureLoot()
{
    if (!g_treasureFilter.query.empty())
        return g_treasureFilter.matches[g_treasure];
    return g_treasure == 0 ? TreasureLoot(g_chestLootGroup) : TreasureLootForSource(g_treasure);
}

bool TreasureMapAvailable()
{
    return g_treasure != 0 && (g_treasureFilter.query.empty() || !CurrentTreasureLoot().empty());
}

void TreasureInput(u64 down)
{
    std::string query;
    if (CatalogSearchInput(down, g_treasureFilter.query, T(Msg::FindLoot),
                           T(Msg::NameInEnglishOrRussianLabel),
                           "HOSTVIEW_TREASURE_SEARCH", query))
    {
        CatalogSelection selection;
        selection.category = g_treasure;
        g_treasureFilter.Apply(query, selection, TreasureLootForSource, [](const TreasureReward& reward) {
            return std::pair{reward.nameEn, reward.nameRu};
        }, true);
        g_treasure = selection.category;
        g_chestLootPage = 0;
#ifdef BOTW_HOSTVIEW
        std::printf("TREASURESEARCH\t%s\t%d", g_treasureFilter.query.c_str(), g_treasure);
        for (int i = 0; i < TreasureCount; ++i)
            std::printf("\t%zu", g_treasureFilter.query.empty() ? TreasureLootForSource(i).size()
                                                              : g_treasureFilter.matches[i].size());
        std::printf("\n");
#endif
        return;
    }

    if (down & HidNpadButton_AnyDown)
        g_treasure = std::min(TreasureCount - 1, g_treasure + 1);
    else if (down & HidNpadButton_AnyUp)
        g_treasure = std::max(0, g_treasure - 1);
    if (g_treasure == 0)
    {
        if (g_treasureFilter.query.empty() && (down & (HidNpadButton_ZL | HidNpadButton_ZR)))
        {
            const int direction = down & HidNpadButton_ZR ? 1 : -1;
            g_chestLootGroup = (g_chestLootGroup + direction + ChestLootGroups) % ChestLootGroups;
            g_chestLootPage = 0;
        }
        else if (down & (HidNpadButton_AnyLeft | HidNpadButton_AnyRight))
        {
            const int direction = down & HidNpadButton_AnyRight ? 1 : -1;
            const int size = static_cast<int>(CurrentTreasureLoot().size());
            const int last = size > 0 ? (size - 1) / ChestLootPageSize : 0;
            g_chestLootPage = std::max(0, std::min(last, g_chestLootPage + direction));
        }
    }
    else if ((down & HidNpadButton_A) && TreasureMapAvailable())
    {
        const TreasureCard& card = TreasureCards[g_treasure];
        g_materialRequest = {card.actor, TreasureName(card), {}, Icons::ItemPath(DepositIcons[g_treasure - 1])};
    }
}

void TreasureTab()
{
    const bool russian = Localization::IsRussian();
    const TreasureCard& card = TreasureCards[g_treasure];
    const bool chest = g_treasure == 0;
    const bool searching = !g_treasureFilter.query.empty();
    const float top = HeaderH() + 14, left = 24, gap = 16, rowHeight = 32;
    const float mainWidth = ScreenW * 0.52f, right = left + mainWidth + gap;
    const float rightWidth = ScreenW - right - 24, bottom = ScreenH - FooterH - 16;
    Rect(left, top, mainWidth, bottom - top, PanelColor);
    CatalogSearchField(right, top, rightWidth, g_treasureFilter.query, T(Msg::SearchLoot));
    const float lootTop = top + 36;
    Rect(right, lootTop, rightWidth, bottom - lootTop, PanelColor);

    for (int i = 0; i < TreasureCount; ++i)
    {
        const float y = top + i * rowHeight;
        if (g_treasure == i)
            Rect(left, y, mainWidth, rowHeight, ChipColor);
        if (i == 0)
            Icons::Ui("tab-treasure", left + 10, y + 4, 24);
        else
            Icons::Item(DepositIcons[i - 1], left + 10, y + 4, 24);
        Text(TreasureName(TreasureCards[i]), left + 42, y + 23, 0.43f, g_treasure == i ? Accent : TextColor);
        if (searching)
            Text(Number(g_treasureFilter.matches[i].size()), left + mainWidth - 14, y + 23,
                 SmallText, TextDim, ALIGN_RIGHT);
    }

    float y = top + rowHeight * TreasureCount + 32;
    Text(T(Msg::WhereToLook), left + 14, y, SmallText, Accent);
    y += 26;
    std::string areas = russian ? card.areasRu : card.areasEn;
    if (chest)
        areas += T(Msg::ShrinesDivineBeastsMonsterCampsAndBuried);
    for (const std::string& line : Wrap(areas, 0.40f, mainWidth - 28))
    {
        Text(line, left + 14, y, 0.40f, TextColor);
        y += 22;
    }
    if (!chest)
    {
        y += 8;
        Text((T(Msg::MapLocations)) + Number(card.places),
             left + 14, y, SmallText, TextDim);
    }

    constexpr Msg groups[] = {Msg::Gear, Msg::Arrows, Msg::Ores, Msg::Rupees, Msg::HorseGear, Msg::Other};
    const auto& loot = CurrentTreasureLoot();
    y = lootTop + 29;
    Text(T(Msg::PossibleContents), right + 14, y, 0.50f, TextColor);
    y += 27;
    if (searching)
    {
        Text((T(Msg::Matches)) + Number(loot.size()), right + 14, y, SmallText, Accent);
        y += 24;
    }
    else if (chest)
    {
        const char* const groupName = T(groups[g_chestLootGroup]);
        Text(std::string(groupName) + " · " + Number(loot.size()), right + 14, y, SmallText, Accent);
        y += 24;
    }
    if (searching && loot.empty())
        Text(T(Msg::NoMatches), right + 14, y, 0.40f, TextDim);

    const int first = chest ? g_chestLootPage * ChestLootPageSize : 0;
    const int end = std::min(first + ChestLootPageSize, static_cast<int>(loot.size()));
    for (int i = first; i < end; ++i)
    {
        for (const std::string& line : Wrap(TreasureLootName(*loot[i]), 0.40f, rightWidth - 28))
        {
            Text(line, right + 14, y, 0.40f, TextColor);
            y += 21;
        }
        y += 5;
    }
    if (chest && loot.size() > ChestLootPageSize)
    {
        const int pages = (static_cast<int>(loot.size()) + ChestLootPageSize - 1) / ChestLootPageSize;
        Text(Number(g_chestLootPage + 1) + "/" + Number(pages), right + rightWidth - 14,
             bottom - 13, SmallText, TextDim, ALIGN_RIGHT);
    }

    Rect(0, ScreenH - FooterH, ScreenW, FooterH, BarColor);
    Rect(0, ScreenH - FooterH, ScreenW, 1, Hairline);
    auto hints = CompanionNavigationHints();
    hints.push_back({"Up/Down", T(Msg::Card), 0});
    if (chest)
    {
        if (!searching)
            hints.push_back({"ZL ZR", T(Msg::LootType), 1});
        if (loot.size() > ChestLootPageSize)
            hints.push_back({"Left/Right", T(Msg::Page), 2});
    }
    else if (TreasureMapAvailable())
        hints.push_back({"A", T(Msg::OnMap), 1});
    if (searching)
        hints.push_back({"B", T(Msg::Clear), 2});
    hints.push_back({"+", T(Msg::Exit), 0});
    DrawHints(std::move(hints));
}
