constexpr Msg NavigationGroups[] = {
    Msg::NavigationMap, Msg::NavigationSupplies, Msg::NavigationEquipment,
    Msg::NavigationReference, Msg::NavigationProgress
};
const char* const NavigationGroupIcons[] = {"tab-map", "tab-dishes", "tab-armor", "tab-wildlife", "tab-exp"};

struct Hint
{
    std::string keys; // Space-separated SwitchStyle button names.
    std::string label;
    int keep;        // Lower priorities are dropped first if the footer is full.
    int toggle = -1; // Optional switch after the label, 0 off or 1 on.
};

std::vector<Hint> CompanionNavigationHints()
{
    return {{"L R", T(Msg::SectionHint), 4}, {"LS", T(Msg::TabHint), 4}};
}

void DrawCompanionTabs(int tab)
{
    const int group = CompanionNavigation::GroupForTab(tab);
    if (group == 0)
        return;
    constexpr Msg labels[] = {Msg::NavigationMap, Msg::Dishes, Msg::NavigationArmor, Msg::Reserve, Msg::Sell,
                              Msg::EXP, Msg::NavigationWeapons, Msg::NavigationWildlife,
                              Msg::NavigationTreasure, Msg::NavigationMemories, Msg::NavigationNpcs};
    const char* const icons[] = {"", "", "", "", "", "", "tab-weapons", "tab-wildlife", "tab-treasure", "", ""};
    const auto& tabs = CompanionNavigation::Groups[group];
    const float top = PrimaryHeaderH + 3;
    const float baseline = top + 18;
    const std::string glyph = SwitchStyle::ButtonGlyphs(*g_font, "LS");
    float x = Text(glyph.empty() ? "LS" : glyph, 24, baseline, SmallText, TextDim) + 10;
    for (int i = 0; i < tabs.count; ++i)
    {
        const int id = tabs.tabs[i];
        const bool active = id == tab;
        const bool hasIcon = icons[id][0] != '\0' && Icons::HasUi(icons[id]);
        const char* label = T(labels[id]);
        const float width = Width(label, SmallText) + 20 + (hasIcon ? 21 : 0);
        if (active)
            RoundRect(x, top, width, 25, 9, ChipColor);
        if (hasIcon)
            Icons::Ui(icons[id], x + 8, top + 4, 17);
        Text(label, x + (hasIcon ? 31 : 10), baseline, SmallText, active ? Accent : TextDim);
        x += width + 5;
    }
}
