"""Which native records an objparams asset is read into, by the class its classId names (docs/native_install.md 10.4,
Objparams).

An object's parameters are its class's: what the class's meGetSize reports. A class either holds its base's parameters as
its struct's first member (the scene controllers, states, minds, moves, bodies and strategies: one part), or lays its own
part after its base's at the base's size rounded up to the part's alignment (the avatars: avatarParams_s, then the
pinata avatar's part, then the class's own; the actors and the backgrounds the same way). A kind lists those parts in
order. Each part is a native struct, named here without its namespace.
"""

AVATAR = ["avatarParams_s"]
PINATA_AVATAR = AVATAR + ["pinataavatarParams_s"]
SCENE_CONTROL = ["sceneControlObjParams_s"]
ANIM2STAND = ["entityStatePinataAnim2StandParams_s"]
PATH = ["entityStatePinataPathParams_s"]

# Classes whose parameters are not their own struct (their meGetSize reports another's), and classes the retail game's
# class table does not have (its editors and tests: no object is ever made of them, but their assets still install).
OVERRIDES = {
    "avatar": AVATAR,
    "actor": AVATAR + ["actorParams_s"],
    "pinataactor": AVATAR + ["actorParams_s", "pinataactorParams_s"],
    "pinatabg": AVATAR + ["backgroundParams_s", "pinatabgParams_s"],
    "entityAvatarPinataCompetitor": ["entityAvatarPinataCompetitorParams_s"],
    "entityAvatarPinataLifeSweet": PINATA_AVATAR + ["entityAvatarPinataSweetParams_s"],
    "entityAvatarPinataToy": PINATA_AVATAR + ["entityAvatarPinataToyParams_s"],
    "entityAvatarTestMoveData": AVATAR + ["entityAvatarTestMoveDataParams_s"],
    "entityBodyPinataAnimal": ["entityBodyPinataParams_s"],
    "entityMindPinataBasic": ["actorMindParams_s"],
    "entityMindPadControl": ["actorMindParams_s"],
    "entityMindPincam": ["actorMindParams_s"],
    "entityMoveXYZnoG": ["actorMoveParams_s"],
    "entityMoveXZGravity": ["actorMoveParams_s"],
    "entityStrategyPincam": ["actorStrategyParams_s"],
    "entityStatePinataClimb": PATH,
    "entityStatePinataFlyPath": PATH,
    "entityStatePinataWalkPath": PATH,
    "entityStatePinataCocoon": ANIM2STAND,
    "entityStatePinataDizzy": ANIM2STAND,
    "entityStatePinataDrink": ANIM2STAND,
    "entityStatePinataEat": ANIM2STAND,
    "entityStatePinataKnockBack": ANIM2STAND,
    "entityStatePinataProduceReady": ANIM2STAND,
    "entityStatePinataRest": ANIM2STAND,
    "entityStatePinataSpecialOnTarget": ANIM2STAND,
    "entityStatePinataTimeBomb": ANIM2STAND,
    "entitySceneControlPinataLeaderboardsRead": ["entitySceneControlPinataCursorControlParams_s"],
    "entitySceneControlPinataLeaderboardsWrite": ["entitySceneControlPinataPlayParams_s"],
    "entitySceneControlPinataGardenFeatureEditor": ["entitySceneControlPinataGardenFeatureEditorParams_s"],
    "entitySceneControlPinataMateMiniGameEditor": ["entitySceneControlPinataMateMiniGameEditorParams_s"],
}

# Assets whose classId is empty, or whose size is another class's (the stale test asset): read by name. The empty ones
# are opened by name by the classes whose parameters they hold (the path states' "continue" parameters, the minds').
BY_NAME = {
    "aid_objparams_pinata_actorstate_animal_flypathcontinue": "entityStatePinataFlyPath",
    "aid_objparams_pinata_actorstate_animal_walkpathcontinue": "entityStatePinataWalkPath",
    "aid_objparams_pinata_mind_animal": "entityMindPinataAnimal",
    "aid_objparams_pinata_mind_helper": "entityMindPinataAnimal",
    "aid_objparams_pinata_avatar_test_astar": "avatar",
}

# The pinata avatar classes: their own part after the pinata avatar's, or none (PinataAvatarParamsSize).
PINATA_AVATAR_PREFIX = "entityAvatarPinata"


def parts_of(cls, own):
    """The parts of a class's parameters. `own` is the set of params struct names the native program defines."""
    if cls in OVERRIDES:
        return OVERRIDES[cls]
    mine = cls + "Params_s"
    if cls.startswith(PINATA_AVATAR_PREFIX):
        return PINATA_AVATAR + ([mine] if mine in own else [])
    if cls.startswith("entitySceneControl") or cls == "cursor":
        return [mine] if mine in own else SCENE_CONTROL
    if mine in own:
        return [mine]
    return None


def json_name(part):
    """A part's name in the json: its struct's without "Params_s" ("avatar", "pinataavatar", "entityAvatarPinataBag")."""
    return part[:-len("Params_s")]
