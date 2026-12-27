// Shared by the Russian and English Companion renderers.
struct WeaponCard
{
    int category;
    const char* actor;
    const char* nameEn;
    const char* nameRu;
    int attack;
    int guard;
    int durability;
    int arrows;
    const char* effectEn;
    const char* effectRu;
};

constexpr WeaponCard WeaponCards[] = {
#include "../../local-data/include/WeaponCardsData.inc"
};
constexpr int WeaponCategories = 5;

CatalogSelection g_weaponSelection;
CatalogFilter<WeaponCard, WeaponCategories> g_weaponFilter;

const char* WeaponName(const WeaponCard& card)
{
    return Localization::IsRussian() ? card.nameRu : card.nameEn;
}

const std::vector<const WeaponCard*>& AllWeaponsInCategory(int category)
{
    static const auto categories = [] {
        std::vector<std::vector<const WeaponCard*>> result(WeaponCategories);
        for (const WeaponCard& card : WeaponCards)
            result[card.category].push_back(&card);
        for (auto& items : result)
            std::stable_sort(items.begin(), items.end(), [](const WeaponCard* left, const WeaponCard* right) {
                return std::strcmp(WeaponName(*left), WeaponName(*right)) < 0;
            });
        return result;
    }();
    return categories[category];
}

const std::vector<const WeaponCard*>& WeaponsInCategory(int category)
{
    return g_weaponFilter.query.empty() ? AllWeaponsInCategory(category) : g_weaponFilter.matches[category];
}

void WeaponInput(u64 down, u64 held)
{
    std::string query;
    if (CatalogSearchInput(down, g_weaponFilter.query, T(Msg::FindAWeapon),
                           T(Msg::NameInEnglishOrRussianLabel),
                           "HOSTVIEW_WEAPON_SEARCH", query))
    {
        g_weaponFilter.Apply(query, g_weaponSelection, AllWeaponsInCategory, [](const WeaponCard& card) {
            return std::pair{card.nameEn, card.nameRu};
        }, true);
#ifdef BOTW_HOSTVIEW
        std::printf("WEAPONSEARCH\t%s\t%d\t%zu\n", g_weaponFilter.query.c_str(), g_weaponSelection.category,
                    WeaponsInCategory(g_weaponSelection.category).size());
#endif
        return;
    }
    CatalogInput(g_weaponSelection, WeaponCategories,
                 static_cast<int>(WeaponsInCategory(g_weaponSelection.category).size()), down, held);
}

void WeaponsTab()
{
    const bool russian = Localization::IsRussian();
    constexpr Msg categories[] = {Msg::OneHanded, Msg::TwoHanded, Msg::Spears, Msg::Bows, Msg::Shields};
    const float left = 24, categoryY = HeaderH() + 14;
    float chipX = left;
    for (int i = 0; i < WeaponCategories; ++i)
    {
        const std::string label = std::string(T(categories[i])) + "  " + Number(WeaponsInCategory(i).size());
        const float width = Width(label, SmallText) + 22;
        const bool active = i == g_weaponSelection.category;
        RoundRect(chipX, categoryY, width, 27, 13.5f, active ? ChipColor : PanelColor);
        Text(label, chipX + 11, categoryY + 19, SmallText, active ? Accent : TextDim);
        chipX += width + 7;
    }

    const auto& weapons = WeaponsInCategory(g_weaponSelection.category);
    const float top = categoryY + 72, listWidth = ScreenW * 0.41f, rowHeight = 32;
    const float detailX = left + listWidth + 26, detailW = ScreenW - detailX - 24;
    CatalogSearchField(left, categoryY + 34, listWidth, g_weaponFilter.query,
                       T(Msg::SearchByNameLabel));
    Rect(left, top, listWidth, rowHeight * CatalogRows, PanelColor);
    Rect(detailX, top, detailW, rowHeight * CatalogRows, PanelColor);
    if (weapons.empty())
    {
        Text(T(Msg::NoWeaponsFound), detailX + 18, top + 36, 0.46f, TextColor);
        CatalogFooter(false, !g_weaponFilter.query.empty());
        return;
    }
    for (int row = 0; row < CatalogRows && g_weaponSelection.scroll + row < static_cast<int>(weapons.size()); ++row)
    {
        const int index = g_weaponSelection.scroll + row;
        const WeaponCard& card = *weapons[index];
        const float y = top + row * rowHeight;
        if (index == g_weaponSelection.cursor)
            Rect(left, y, listWidth, rowHeight, ChipColor);
        Icons::Item(card.actor, left + 10, y + 4, 24);
        Text(Fit(WeaponName(card), 0.40f, listWidth - 118), left + 42, y + 23, 0.40f,
             index == g_weaponSelection.cursor ? Accent : TextColor);
        const std::string power = Number(card.guard > 0 ? card.guard : card.attack);
        Text(card.arrows > 1 ? power + " × " + Number(card.arrows) : power,
             left + listWidth - 12, y + 23, SmallText, TextDim, ALIGN_RIGHT);
    }

    const WeaponCard& card = *weapons[g_weaponSelection.cursor];
    const float x = detailX + 18, width = detailW - 36;
    float y = top + 38;
    Icons::Item(card.actor, x, top + 14, 54);
    for (const std::string& line : Wrap(WeaponName(card), 0.57f, width - 68))
    {
        Text(line, x + 68, y, 0.57f, TextColor);
        y += 28;
    }
    y = std::max(y, top + 94);
    const auto stat = [&](const char* label, const std::string& value) {
        Text(label, x, y, 0.42f, TextDim);
        Text(value, x + width, y, 0.45f, Gold, ALIGN_RIGHT);
        y += 27;
    };
    if (card.guard > 0)
    {
        stat(T(Msg::BaseGuard), Number(card.guard));
        if (card.attack > 0)
            stat(T(Msg::ShieldBashDamage), Number(card.attack));
    }
    else
    {
        const std::string attack = Number(card.attack);
        stat(T(Msg::BaseAttack),
             card.arrows > 1 ? attack + " × " + Number(card.arrows) : attack);
    }
    stat(T(Msg::BaseDurability), Number(card.durability));
    for (const std::string& line : Wrap(russian ? card.effectRu : card.effectEn, SmallText, width))
    {
        Text(line, x, y + 8, SmallText, TextColor);
        y += 20;
    }
    Text(Number(g_weaponSelection.cursor + 1) + "/" + Number(weapons.size()), left + listWidth, top + rowHeight * CatalogRows + 21,
         SmallText, TextDim, ALIGN_RIGHT);

    CatalogFooter(false, !g_weaponFilter.query.empty());
}
