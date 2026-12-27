"""Names and alias rules shared by the NPC and quest generators."""


UNNAMED = {"GreatFairyBeforeRevival", "NPC_GodVoice", "NPC_SystemTextBoard", "NPC_SystemTextBook"}
DK_TREE = "TwnObj_Village_Korok_DekuTree_A_02"
DLC_MONUMENTS = {"BalladOfHeroGerudo", "BalladOfHeroGoron", "BalladOfHeroZora", "BalladOfHeroRito"}


class NpcIdentity:
    def __init__(self, names, actors):
        self.names = names
        self.actors = actors

    def resolve(self, actor):
        seen = set()
        while actor and actor not in seen:
            if self.names.get(actor):
                return actor
            seen.add(actor)
            actor = self.actors.get(actor, {}).get("systemSameGroupActorName", "")
        return ""

    def giver(self, quest):
        if quest["Name"] in DLC_MONUMENTS:
            return ""
        actor = self.resolve(quest.get("Orderer", ""))
        return self.names.get(actor, "")


def monument_point(quest):
    if quest["Name"] not in DLC_MONUMENTS:
        return None
    for step in quest["Steps"]:
        for marker in step.get("IndicatorActors", ()):
            if marker["Name"] == "FldObj_DLC_HeroMapRelief_A_01" and marker.get("Location"):
                return marker["Location"]["X"], marker["Location"]["Z"]
    raise ValueError(f'No monument in {quest["Name"]}')
