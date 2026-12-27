constexpr int CatalogRows = 10;

struct CatalogSelection
{
    int category = 0;
    int cursor = 0;
    int scroll = 0;
    int held = 0;
};

void CatalogInput(CatalogSelection& selection, int categories, int items, u64 down, u64 held)
{
    if (down & (HidNpadButton_ZL | HidNpadButton_ZR))
    {
        const int direction = down & HidNpadButton_ZR ? 1 : -1;
        const int category = (selection.category + direction + categories) % categories;
        selection = {};
        selection.category = category;
        return;
    }

    constexpr u64 vertical = HidNpadButton_AnyUp | HidNpadButton_AnyDown;
    selection.held = held & vertical ? selection.held + 1 : 0;
    const u64 repeat = selection.held > 18 && selection.held % 4 == 0 ? held & vertical : 0;
    const u64 buttons = down | repeat;
    int move = 0;
    if (buttons & HidNpadButton_AnyDown)
        move = 1;
    else if (buttons & HidNpadButton_AnyUp)
        move = -1;
    else if (buttons & HidNpadButton_AnyRight)
        move = CatalogRows - 1;
    else if (buttons & HidNpadButton_AnyLeft)
        move = 1 - CatalogRows;
    selection.cursor = std::max(0, std::min(items - 1, selection.cursor + move));
    selection.scroll = std::max(selection.cursor - CatalogRows + 1, std::min(selection.scroll, selection.cursor));
}

std::u32string CatalogSearchKey(const std::string& text)
{
    auto key = Utf8::Decode(text);
    for (char32_t& letter : key)
    {
        if ((letter >= U'A' && letter <= U'Z') || (letter >= U'А' && letter <= U'Я'))
            letter += 32;
        if (letter == U'Ё' || letter == U'ё')
            letter = U'е';
    }
    constexpr char32_t spaces[] = U" \t\r\n\u00a0";
    const auto first = key.find_first_not_of(spaces);
    return first == std::u32string::npos ? std::u32string()
        : key.substr(first, key.find_last_not_of(spaces) - first + 1);
}

template <typename Card, int Categories>
struct CatalogFilter
{
    std::string query;
    std::vector<const Card*> matches[Categories];

    template <typename Cards, typename Names>
    void Apply(const std::string& text, CatalogSelection& selection, Cards all, Names names, bool findCategory = false)
    {
        const auto key = CatalogSearchKey(text);
        query = key.empty() ? std::string() : text;
        for (int i = 0; i < Categories; ++i)
        {
            matches[i].clear();
            if (key.empty())
                continue;
            for (const Card* card : all(i))
            {
                const auto labels = names(*card);
                if (CatalogSearchKey(labels.first).find(key) != std::u32string::npos ||
                    CatalogSearchKey(labels.second).find(key) != std::u32string::npos)
                    matches[i].push_back(card);
            }
        }
        int category = selection.category;
        if (findCategory && !key.empty() && matches[category].empty())
        {
            for (int i = 0; i < Categories; ++i)
                if (!matches[i].empty())
                {
                    category = i;
                    break;
                }
        }
        selection = {};
        selection.category = category;
    }
};

bool CatalogSearchInput(u64 down, const std::string& current, const char* header, const char* guide,
                        const char* testInput, std::string& next)
{
    if ((down & HidNpadButton_B) && !current.empty())
    {
        next.clear();
        return true;
    }
    if (!(down & HidNpadButton_StickR))
        return false;
#ifdef BOTW_HOSTVIEW
    (void)header;
    (void)guide;
    if (const char* text = std::getenv(testInput))
    {
        next = text;
        return true;
    }
    return false;
#else
    (void)testInput;
    SwkbdConfig keyboard;
    if (R_FAILED(swkbdCreate(&keyboard, 0)))
        return false;
    swkbdConfigMakePresetDefault(&keyboard);
    swkbdConfigSetType(&keyboard, SwkbdType_All);
    swkbdConfigSetHeaderText(&keyboard, header);
    swkbdConfigSetGuideText(&keyboard, guide);
    swkbdConfigSetInitialText(&keyboard, current.c_str());
    swkbdConfigSetReturnButtonFlag(&keyboard, false);
    swkbdConfigSetStringLenMax(&keyboard, 32);
    char text[129] = {};
    const Result result = swkbdShow(&keyboard, text, sizeof(text));
    swkbdClose(&keyboard);
    if (R_FAILED(result))
        return false;
    next = text;
    return true;
#endif
}

void CatalogSearchField(float x, float y, float width, const std::string& query, const char* placeholder)
{
    RoundRect(x, y, width, 27, 8, PanelColor);
    const float prompt = Text("RS", x + 10, y + 19, SmallText, Accent);
    const std::string label = query.empty() ? placeholder : query;
    Text(Fit(label, SmallText, x + width - 20 - prompt), prompt + 12, y + 19, SmallText,
         query.empty() ? TextDim : TextColor);
}

void CatalogFooter(bool mapPin = false, bool clearSearch = false)
{
    Rect(0, ScreenH - FooterH, ScreenW, FooterH, BarColor);
    Rect(0, ScreenH - FooterH, ScreenW, 1, Hairline);
    auto hints = CompanionNavigationHints();
    hints.insert(hints.end(), {{"Up/Down", T(Msg::Move), 0},
                               {"Left/Right", T(Msg::Page), 2},
                               {"ZL ZR", T(Msg::Type), 3}});
    if (mapPin)
        hints.push_back({"A", T(Msg::OnMap), 1});
    if (clearSearch)
        hints.push_back({"B", T(Msg::Clear), 2});
    hints.push_back({"+", T(Msg::Exit), 0});
    DrawHints(std::move(hints));
}
