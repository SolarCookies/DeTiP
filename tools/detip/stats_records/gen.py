"""The stats kinds' verified fields: the common part by hand, each kind's own fields from the beta PDB made retail and
checked against every asset of the kind (a field stops a kind's list at the first one the data disagrees with), then
the segments, renames and hand placed members where the retail build moved from the beta (docs/native_install.md 10.4,
Statspinata).

The generator of the stats records (game/stats/stats_types.h, stats_members.h) and of the statspinata converter's parts
(install/converters/statspinata.cpp). Run from this folder:

  python dumpstats.py <game folder holding Beta>   every statspinata asset's .data into stats.pkl
  set DETIP_BETA_PDB=<the beta build's PinataParadiseR.pdb>
  python gen.py                                    fields.json: each kind's members, offset, type and path
  python cgen2.py                                  parts.json, records.txt, tables.txt and conv_parts.txt
  python emit.py                                   those written between the generated markers of the three files

A member a native reader needs that the lists leave out goes in HAND (or a segment), then all three are emitted again,
the converter's version raised and the assets installed again."""
import io, contextlib, re, sys, json
import fit, score, retail, kinds

exec(open('inserts.py').read(), fit.__dict__)

# The common part (statsCommon_s, 744 bytes), by hand from the retail readers and the data. (offset, type, name)
COMMON = [
    (0, 'i32', 'ownTag'), (4, 'char[32]', 'name'), (36, 'char[32]', 'assetModel'),
    (72, 'char[128]', 'assetFilters.animFilter'), (200, 'char[128]', 'assetFilters.animEventsFilter'),
    (328, 'char[128]', 'assetFilters.requirementsFilter'), (456, 'char[128]', 'assetFilters.defaultModel'),
    (584, 'aid', 'icon'), (592, 'aid', 'callout'), (600, 'aid', 'actionAbilities'), (608, 'aid', 'actionInterface'), (616, 'aid', 'expression'),
    (624, 'i32', 'useOwnModel'), (628, 'i32', 'canBeAttackedByRuffian'),
    (632, 'i32', 'pricing.price'), (636, 'i32', 'pricing.booty'), (640, 'f32', 'pricing.buyRate'),
    (648, 'i32', 'inheritParentModelScale'), (652, 'f32', 'drawnScale'), (656, 'aid', 'reactionAid'),
    (664, 'i32', 'numberSweets'), (668, 'i32', 'gameLevel'), (672, 'i32', 'objectStrength'), (676, 'f32', 'noveltyTime'),
    (680, 'i32', 'hasPathObjectButNoAStarOccupancy'), (684, 'i32', 'hasAStarOccupancy'), (688, 'i32', 'aStarOccupancyModel'),
    (692, 'u32', 'aStarVolumeMask'), (696, 'i32', 'canConstrainAStarFreeSpace'), (700, 'i32', 'aStarRepresentation'),
    (704, 'i32', 'food'), (708, 'i32', 'trading'),
    (712, 'i32', 'hasTrigger'), (716, 'f32', 'triggerRange'), (720, 'i32', 'activateTriggers'), (724, 'f32', 'activateTriggerRange'),
    (728, 'i32', 'effectsAStarWhenPickedUp'), (736, 'i32', 'excludeFromJournal'),
]

BASES = {'statsActorCommon_s', 'statsAvatarCommon_s', 'statsAvatarBifCommon_s', 'statsCommon_s'}


def verified(kind):
    """The kind's own fields (past the common part) up to the first one the data disagrees with."""
    if kinds.KINDS[kind] == 'statsCommon_s':
        return []
    f, size = fit.fitted(kind)
    out = []
    data = score.assets(kind)
    for o, t, n in f:
        if t.startswith('UNDEFINED') or o + score.width(t) > len(data[0]):
            break
        if any(not score.ok(t, d[o:o + score.width(t)]) for d in data):
            break
        if n in CUT.get(kind, ()):
            break
        out.append((o, t, n))
    return out


# Fields a kind stops before so that a struct two kinds share has the same members in both (the life sweet's common
# sweet stats stop at useFX).
CUT = {'avatar_accessory': ('givesAutoSpecialAbility',), 'avatar_sweet': ('sweetStats.sweetFX',), 'avatar_lifesweet': ('sweetStats.sweetFX',)}


def animal():
    """The animal: the generated list to the mate data, then the parts placed by the data."""
    f, size = fit.fitted('actor_animal')
    head = [x for x in f if x[0] < 1652 or x[2] == 'mateData.transformToTag']
    head = [x for x in head if x[0] <= 1652]
    mate = lambda base, prefix: [(base, 'i32', prefix + 'eggTag'), (base + 4, 'i32', prefix + 'homeTag'), (base + 8, 'cue', prefix + 'mateTune'), (base + 12, 'i32', prefix + 'transformToTag'), (base + 16, 'aid', prefix + 'miniGameData'), (base + 24, 'f32', prefix + 'heartBrokenDuration'), (base + 28, 'f32', prefix + 'distanceScale')]
    head = [x for x in head if not x[2].startswith('mateData.')] + mate(1640, 'mateData.')
    specials = [(1672, 'i32', 'mateDataSpecials[0].partnerTag'), (1680, 'aid', 'mateDataSpecials[0].mateAid')] + mate(1688, 'mateDataSpecials[0].mateData.')
    import seg
    s1, _ = seg.segment('actor_animal', 'evolutionTag', 1720, 'animalLoctext')
    s2, _ = seg.segment('actor_animal', 'bedroomPropsAid', 2272, 'tricks.secondaryTrickNumLoops')
    s3, _ = seg.segment('actor_animal', 'dislikesBadSmells', 2348, None)
    out = head + specials + s1 + s2 + s3 + HAND['actor_animal']
    out.sort(key=lambda x: x[0])
    return out


# Kinds whose beta layout moves in the retail build: after the verified prefix, segments of the beta layout placed where
# the data shows them (start field, its retail offset, the field the segment stops before).
SEGMENTS = {
    'actor_helper': [('introPip', 1784, 'speechPhraseFilter')],
    'avatar_accessory': [('accessoryPos', 748, 'appearParticle'), ('appearParticle', 752, None)],
    'avatar_bifplant': [('bifcommon.numGrowthStages', 868, 'bifcommon.miscAid'), ('bifcommon.miscAid', 880, 'startGrowingFXDuration'), ('startGrowingFXDuration', 928, 'weed.venusflytrap.headRegrowthAid')],
    'avatar_biftree': [('bifcommon.numGrowthStages', 868, 'bifcommon.miscAid'), ('bifcommon.miscAid', 880, 'waterMeter.waterLevel'), ('waterMeter.waterLevel', 928, 'specAid'), ('specAid', 1072, None)],
    'avatar_cursor': [('emitterAid', 1008, None)],
    'avatar_sweet': [('dizzy', 1124, None)],
    'avatar_lifesweet': [('priceIncrease', 1124, None)],
}


def own_fields(kind):
    if kind == 'actor_animal':
        return animal()
    out = verified(kind)
    import seg
    for start, at, end in SEGMENTS.get(kind, ()):
        part, _ = seg.segment(kind, start, at, end)
        out += part
    out = [x for x in out if x[2] not in EXCLUDE.get(kind, ())]
    out += HAND.get(kind, [])
    out.sort(key=lambda x: x[0])
    out = [(o, t, RENAME.get(kind, {}).get(o, n)) for o, t, n in out]
    if kind in SYNTHETIC:
        # A retail kind the beta has no struct for: the base's members under its member, then the kind's own.
        struct, base, member = SYNTHETIC[kind]
        retail.PATHTYPE['%s:%s' % (struct, member)] = base
        for path, tn in list(retail.PATHTYPE.items()):
            if path.startswith(base + ':') and path != base + ':':
                retail.PATHTYPE['%s:%s.%s' % (struct, member, path.split(':', 1)[1])] = tn
        retail.PATHTYPE.update({path: tn for path, tn in SYNTHETIC_TYPES.items() if path.startswith(struct + ':')})
        out = [(o, t, n if (o, t, n) in SYNTHETIC_OWN.get(kind, []) else member + '.' + n) for o, t, n in out]
    return out


# Retail kinds the beta has no struct for, given one of their own (the struct, its base and the member holding it), and
# their own members (placed by HAND).
SYNTHETIC = {'avatar_crate': ('statsAvatarCrate_s', 'statsAvatarCommon_s', 'avatarCommon'), 'avatar_surface': ('statsAvatarSurface_s', 'statsAvatarCommon_s', 'avatarCommon'), 'avatar_zztoy': ('statsAvatarToy_s', 'statsAvatarCommon_s', 'avatarCommon')}

# The toys' own members, from the toy's and the trap's readers and the data (a train, a pod or a prop by kind).
TOY = [(840, 'i32', 'kind'), (844, 'i32', 'hasActions'), (848, 'i32', 'canBeSquashed'), (852, 'i32', 'snapsToSurface'), (856, 'u8', 'maxUserSize'), (857, 'u8', 'squashSize'),
       (864, 'f32', 'speeds.base'), (868, 'f32', 'speeds.lowest'), (872, 'f32', 'speeds.highest'), (876, 'f32', 'speeds.riderShare'), (880, 'f32', 'speeds.gardenValueTop'), (884, 'cue', 'engineCue'),
       (888, 'i32', 'makesSweets'), (896, 'aid', 'sweetPickUpFx'), (904, 'aid', 'sweetDropFx'), (912, 'i32', 'sweetTag'), (916, 'f32', 'sweetTime'), (920, 'i32', 'pinatasReact'),
       (924, 'u8', 'reactTurns'), (928, 'u32', 'podValue')]
# The nested members of the synthetic kinds' own, by path, and the struct each is.
SYNTHETIC_TYPES = {'statsAvatarToy_s:speeds': 'statsAvatarToySpeeds_s'}
SYNTHETIC_OWN = {'avatar_crate': [(840, 'i32', 'kind')], 'avatar_surface': [(840, 'aid', 'texture')], 'avatar_zztoy': TOY}


# Members the retail build moved within a struct the data cannot tell apart: the bif value table keeps three of the
# beta's six values (young, mature and old, which the plant's readers read at maturity 2, 4 and 8; the mature one is
# also the first catalyst's scale), so the seed hole growth scale and the wait for water follow at +860 and +864.
BIF_VALUE = {848: 'bifcommon.value.young', 852: 'bifcommon.value.mature', 856: 'bifcommon.value.old', 860: 'bifcommon.seedHoleGrowthScale', 864: 'bifcommon.waitForWaterTime'}
RENAME = {'avatar_bifplant': BIF_VALUE, 'avatar_biftree': BIF_VALUE}


# The actors' words the retail build added: two before the hit triangle (stage 1 reads the effects' scale at +1424 and
# the float icon's height at +1428) and the special ability's automatic ability (+1484, padding in the beta).
ACTOR = [(1424, 'f32', 'actorCommon.fxScale'), (1428, 'f32', 'actorCommon.floatIconHeight'), (1484, 'i32', 'actorCommon.specialAbility.automaticAbilityId')]
# The plants' and trees' float icon height after their anim blending (stage 1 reads +920 of a garden object's stats).
BIF = [(920, 'f32', 'bifcommon.floatIconHeight')]
# The sweets' common stats past useFX: the effect and the cue as names (128 bytes each), then the bad smell.
SWEET_STATS = [(860, 'char[128]', 'sweetStats.sweetFX'), (988, 'char[128]', 'sweetStats.sweetCue'), (1116, 'i32', 'sweetStats.hasBadSmell'), (1120, 'f32', 'sweetStats.badSmellRange')]


# Members placed by hand where the retail build moved from the beta or kept its text (an asset filter, a cue id or a
# scene that is a 128 or 256 byte string rather than an 8 byte aid or a 32 bit hash), each where the readers and the
# data show it (docs/native_install.md 10.4, Statspinata).
HAND = {
    'avatar_bifplant': [(1100, 'i32', 'vegetable.noHead'), (1136, 'f32', 'weed.venusflytrap.delayTime'), (1144, 'aid', 'weed.venusflytrap.headRegrowthAid'), (1152, 'i32', 'weed.venusflytrap.tagDb'),
                        (1156, 'i32', 'weed.venusflytrap.oldAgeNumVolumes'), (1160, 'i32', 'weed.venusflytrap.matureNumVolumes'), (1164, 'i32', 'weed.venusflytrap.fightAbility')]
                       + [(1168 + 8 * i + 4 * j, t, 'weed.venusflytrap.outCome[%d].%s' % (i, n)) for i in range(21) for j, (t, n) in enumerate((('i32', 'fightValueComparison'), ('f32', 'injureProbability')))]
                       + [(1336, 'f32', 'biteStrength'), (1344, 'aid', 'stingTexture'), (1352, 'i32', 'tinkeredInTo')] + BIF,
    'avatar_biftree': BIF,
    'avatar_flowerhead': [(904, 'i32', 'tinkeredInTo')],
    'avatar_crate': [(840, 'i32', 'kind')],
    'avatar_zztoy': TOY,
    # The cursor's target sound is a cue name (128 bytes); its emitter, height and appearance follow it (a segment).
    'avatar_cursor': [(880, 'char[128]', 'sfxId')],
    # A home's aids follow its one bed word; its interior's audio cue (the lullaby the house plays) comes last.
    'avatar_home': [(848, 'aid', 'viewInteriorAid'), (856, 'aid', 'usersAid'), (864, 'aid', 'locatorEmitterAid'), (872, 'aid', 'produceShed.produceFlyEmitterAid'),
                    (880, 'aid', 'produceShed.produceHitEmitterAid'), (888, 'f32', 'produceShed.initialVelocity'), (892, 'f32', 'produceShed.maxFXHeight'), (896, 'cue', 'interiorAudioCue')],
    # The sweets' effect and cue are names (128 bytes each) and the bad smell follows them; the effects follow (a segment).
    'avatar_sweet': SWEET_STATS,
    'avatar_lifesweet': SWEET_STATS,
    'avatar_produce': [(844, 'i32', 'canBeSquashed')],
    # The projectile's two emitters come first, then their scales, the sounds, the explosion, the fade and the spin.
    'avatar_projectile': [(848, 'aid', 'hitflashEmitter'), (856, 'f32', 'tailEffectScale'), (860, 'f32', 'hitFlashEffectScale'), (864, 'cue', 'projectileHitSfx'), (868, 'cue', 'projectileMovementSfx'),
                          (872, 'i32', 'explodeProjectileId'), (876, 'f32', 'fadeOutTime'), (880, 'f32', 'projectileRotationSpeed.p'), (884, 'f32', 'projectileRotationSpeed.y'), (888, 'f32', 'projectileRotationSpeed.r')],
    # The signpost's xui scene is a name (256 bytes); its sub garden, thread, default anim and texture override follow.
    'avatar_zzsignpost': [(848, 'char[256]', 'xuiScene.scene'), (1104, 'aid', 'subGardenScriptAid'), (1112, 'i32', 'threadId'), (1116, 'i32', 'playsDefaultAnim'), (1120, 'aid', 'texture'), (1128, 'char[32]', 'textureOverride')],
    # The actors' added words (ACTOR), the helpers' speech and intro, and the animal's tail as the retail build lays it
    # out: the first sighting's cutscene and audio cue (a cue name, 128 bytes), then the beta's members to the first
    # trick (a segment); the happiest value's scale and the competitions' words; the tag's name (256 bytes), the
    # character the animal's lines are given by and its texture variant.
    'actor_helper': ACTOR + [(1656, 'char[128]', 'gossipFilter'), (1856, 'char[128]', 'speechPhraseFilter'), (1984, 'aid', 'introCutsceneId'), (1992, 'char[128]', 'introCueId'), (2120, 'i32', 'canInteractWithAnimals')],
    'actor_animal': ACTOR + [(2136, 'aid', 'firstSightingId'), (2144, 'char[128]', 'firstSightingAudioCue'), (2320, 'i32', 'competitionRank'), (2324, 'i32', 'competitionRankAlt'),
                             (2316, 'f32', 'happiestValueScale'), (2328, 'f32', 'racerScale'), (2332, 'f32', 'standScale'), (2336, 'i32', 'fightsOwnKind'), (2368, 'char[256]', 'tagName'), (2624, 'aid', 'characterAid'), (2640, 'i32', 'textureVariant')],
    'avatar_surface': [(840, 'aid', 'texture')],
    'avatar_shopkeeper': [(840, 'char[128]', 'gossipFilter'), (968, 'char[128]', 'speechPhraseFilter'), (1096, 'aid', 'shopReqsLoctext'), (1104, 'aid', 'introCutsceneId'), (1112, 'char[128]', 'introCueId')],
}


# Fields of the beta's layout the retail build holds otherwise, left out of the verified list so that HAND places them
# (a cue or a scene kept as a name, the projectile's emitters and scales in another order).
EXCLUDE = {'avatar_cursor': ('sfxId',), 'avatar_projectile': ('tailEffectScale', 'hitflashEmitter'), 'avatar_zzsignpost': ('xuiScene.scene',)}


def json_name(path, root=''):
    """The json name: the path without the base parts (actorCommon., avatarCommon., bifcommon.)."""
    parts = path.split('.')
    out = []
    prefix = ''
    for p in parts:
        full = prefix + p
        prefix = full + '.'
        if retail.PATHTYPE.get(root + ':' + full) in BASES:
            continue
        out.append(p)
    return '.'.join(out)


if __name__ == '__main__':
    result = {}
    for kind in kinds.KINDS:
        f = own_fields(kind)
        struct = SYNTHETIC[kind][0] if kind in SYNTHETIC else kinds.KINDS[kind]
        result[kind] = {'struct': struct, 'size': kinds.SIZES[kind], 'fields': [(o, t, n, json_name(n, struct)) for o, t, n in f]}
        print('%-24s %4d fields, named to %4d of %4d' % (kind, len(f), (f[-1][0] + score.width(f[-1][1])) if f else 744, kinds.SIZES[kind]))
    json.dump({'common': COMMON, 'kinds': result, 'pathtype': retail.PATHTYPE}, open('fields.json', 'w'), indent=0)
