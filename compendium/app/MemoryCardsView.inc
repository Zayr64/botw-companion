struct MemoryCard
{
    int category;
    int photo; // 1–12 are album photos. Impa reveals the last spot after all twelve.
    uint32_t flag;
    float x, z;
    const char* nameEn;
    const char* nameRu;
    const char* placeEn;
    const char* placeRu;
    const char* hintEn;
    const char* hintRu;
};

constexpr MemoryCard MemoryCards[] = {
#include "../../local-data/include/MemoryCardsData.inc"
};
constexpr int MemoryCategories = 3;
static_assert(sizeof(MemoryCards) / sizeof(*MemoryCards) == 23, "The Adventure Log has 18 memories and five DLC scenes");

CatalogSelection g_memorySelection;

const std::vector<const MemoryCard*>& MemoriesInCategory(int category)
{
    static const auto categories = [] {
        std::vector<std::vector<const MemoryCard*>> result(MemoryCategories);
        for (const MemoryCard& card : MemoryCards)
            result[card.category].push_back(&card);
        return result;
    }();
    return categories[category];
}

void MemoryInput(u64 down, u64 held)
{
    CatalogInput(g_memorySelection, MemoryCategories,
                 static_cast<int>(MemoriesInCategory(g_memorySelection.category).size()), down, held);
    const MemoryCard& card = *MemoriesInCategory(g_memorySelection.category)[g_memorySelection.cursor];
    if (card.photo > 0 && (down & HidNpadButton_A))
    {
        const bool russian = Localization::IsRussian();
        g_armorRequest = {russian ? card.nameRu : card.nameEn, "romfs:/quest.png",
                          {{card.x, card.z}}, {russian ? card.placeRu : card.placeEn}};
    }
}

void MemoriesTab()
{
    const bool russian = Localization::IsRussian();
    constexpr Msg categories[] = {Msg::PhotoSpots, Msg::MainStory, Msg::TheChampionsBallad};
    const float left = 24, categoryY = HeaderH() + 14;
    float chipX = left;
    for (int i = 0; i < MemoryCategories; ++i)
    {
        const std::string label = std::string(T(categories[i])) + "  " + Number(MemoriesInCategory(i).size());
        const float width = Width(label, SmallText) + 22;
        const bool active = i == g_memorySelection.category;
        RoundRect(chipX, categoryY, width, 27, 13.5f, active ? ChipColor : PanelColor);
        Text(label, chipX + 11, categoryY + 19, SmallText, active ? Accent : TextDim);
        chipX += width + 7;
    }

    const auto& cards = MemoriesInCategory(g_memorySelection.category);
    const float top = categoryY + 40, listWidth = ScreenW * 0.39f, rowHeight = 32;
    const float detailX = left + listWidth + 26, detailW = ScreenW - detailX - 24;
    Rect(left, top, listWidth, rowHeight * CatalogRows, PanelColor);
    Rect(detailX, top, detailW, ScreenH - FooterH - top - 22, PanelColor);
    for (int row = 0; row < CatalogRows && g_memorySelection.scroll + row < static_cast<int>(cards.size()); ++row)
    {
        const int index = g_memorySelection.scroll + row;
        const MemoryCard& card = *cards[index];
        const bool selected = index == g_memorySelection.cursor;
        const bool found = card.flag != 0 && SavefileIO::IsProgressFlagSet(card.flag);
        const float y = top + row * rowHeight;
        if (selected)
            Rect(left, y, listWidth, rowHeight, ChipColor);
        Text(Fit(russian ? card.nameRu : card.nameEn, 0.40f, listWidth - (found ? 48 : 24)),
             left + 12, y + 23, 0.40f, selected ? Accent : TextColor);
        if (found)
            Text("✓", left + listWidth - 12, y + 23, SmallText, Good, ALIGN_RIGHT);
    }

    const MemoryCard& card = *cards[g_memorySelection.cursor];
    const float x = detailX + 18, width = detailW - 36;
    float y = top + 37;
    for (const std::string& line : Wrap(russian ? card.nameRu : card.nameEn, 0.57f, width))
    {
        Text(line, x, y, 0.57f, TextColor);
        y += 28;
    }
    if (card.photo > 0)
    {
        const std::string photo = card.photo == 13 ? (T(Msg::ImpaSPicture))
                                                  : (T(Msg::Photo)) + Number(card.photo);
        Text(photo, x, y + 3, SmallText, TextDim);
        y += 21;
    }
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
    field(T(Msg::Location), russian ? card.placeRu : card.placeEn);
    field(T(Msg::HowToFindIt), russian ? card.hintRu : card.hintEn);
    const char* note = nullptr;
    if (card.photo > 0 && card.photo < 13)
        note = T(Msg::DuringCapturedMemoriesApproachTheGlowingSpot);
    else if (card.category == 2)
        note = T(Msg::ToBeginTheChampionsBalladTameAll);
    if (note)
    {
        for (const std::string& line : Wrap(note, SmallText, width))
        {
            Text(line, x, y + 7, SmallText, TextDim);
            y += 21;
        }
    }
    Text(Number(g_memorySelection.cursor + 1) + "/" + Number(cards.size()),
         left + listWidth, top + rowHeight * CatalogRows + 21, SmallText, TextDim, ALIGN_RIGHT);
    CatalogFooter(card.photo > 0);
}
