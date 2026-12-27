// Shared by the Russian and English material cards.
std::string MaterialCooking(const CookData& data, uint32_t item)
{
    const Actor* ingredient = data.FindActor(item);
    if (!ingredient)
        return {};
    const char* heading = T(Msg::Cooking);
    const auto role = [&](Msg detail) {
        return std::string(heading) + T(detail);
    };
    if (item == data.monsterExtract)
        return role(Msg::RandomizesTheDishSStats);
    if (ingredient->HasTag(Tags::CookEnemy()))
        return role(Msg::MonsterPartForElixirs);

    const CookResult dish = Cook(data, &item, 1);
    if (!dish.failure)
    {
        const Actor* result = data.FindActor(dish.actor);
        if (result && result->display[0])
            return role(Msg::OnItsOwn) + result->display;
    }
    if (ingredient->HasTag(Tags::CookInsect()) || ingredient->HasTag(Tags::CookEMedicine()))
        return role(Msg::UseWithAMonsterPartToMake);
    if (ingredient->HasTag(Tags::CookSpice()))
        return role(Msg::AddToARecipe);
    return {};
}

std::string MaterialStages(const MaterialUse& use, const char* craft)
{
    if (use.tier != OwnedReachable && use.tier != ArmorNotOwned)
        return {};
    std::string text = use.stages & 1 ? craft : "";
    bool firstStar = true;
    for (int star = 1; star <= FountainCount; ++star)
        if (use.stages & (1u << star))
        {
            if (!text.empty())
                text += ", ";
            if (firstStar)
                text += "★";
            text += std::to_string(star);
            firstStar = false;
        }
    return text;
}
