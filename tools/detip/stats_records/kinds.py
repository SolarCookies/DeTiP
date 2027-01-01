import retail
KINDS = {'actor_animal':'statsActorAnimal_s','actor_helper':'statsActorHelper_s','avatar_accessory':'statsAvatarAccessory_s','avatar_bifplant':'statsAvatarBifPlant_s','avatar_biftree':'statsAvatarBifTree_s','avatar_bud':'statsAvatarBud_s','avatar_contract':'statsAvatarCommon_s','avatar_crate':'statsAvatarCommon_s','avatar_cursor':'statsAvatarCursor_s','avatar_egg':'statsAvatarEgg_s','avatar_fence':'statsAvatarFence_s','avatar_fertiliser':'statsAvatarFertiliser_s','avatar_fertiliserpile':'statsAvatarFertiliserPile_s','avatar_flowerhead':'statsAvatarFlowerHead_s','avatar_fruit':'statsAvatarFruit_s','avatar_home':'statsAvatarHome_s','avatar_houseblock':'statsAvatarHouseBlock_s','avatar_journal':'statsAvatarCommon_s','avatar_lifesweet':'statsAvatarLifeSweet_s','avatar_money':'statsAvatarMoney_s','avatar_packet':'statsAvatarPacket_s','avatar_paving':'statsAvatarCommon_s','avatar_produce':'statsAvatarProduce_s','avatar_projectile':'statsAvatarProjectile_s','avatar_prop':'statsAvatarProp_s','avatar_seed':'statsAvatarSeed_s','avatar_seedhole':'statsAvatarSeedHole_s','avatar_shopkeeper':'statsAvatarShopKeeper_s','avatar_slotmachine':'statsAvatarSlotMachine_s','avatar_spade':'statsAvatarSpade_s','avatar_spadepart':'statsAvatarSpadePart_s','avatar_surface':'statsAvatarCommon_s','avatar_sweet':'statsAvatarSweet_s','avatar_vegetable':'statsAvatarVegetable_s','avatar_wateringcan':'statsAvatarWateringCan_s','avatar_zzbag':'statsAvatarBag_s','avatar_zzbouncerboard':'statsAvatarCommon_s','avatar_zzsignpost':'statsAvatarSignpost_s','avatar_zzstore':'statsAvatarCommon_s','avatar_zztoy':'statsAvatarCommon_s','avatar_zztrap':'statsAvatarTrap_s','avatar_zztrickstick':'statsAvatarCommon_s','background_background':'statsCommon_s'}
SIZES = {'actor_animal':2648,'actor_helper':2128,'avatar_accessory':912,'avatar_bifplant':1360,'avatar_biftree':1096,'avatar_bud':912,'avatar_contract':840,'avatar_crate':848,'avatar_cursor':1032,'avatar_egg':872,'avatar_fence':848,'avatar_fertiliser':864,'avatar_fertiliserpile':864,'avatar_flowerhead':912,'avatar_fruit':896,'avatar_home':904,'avatar_houseblock':872,'avatar_journal':840,'avatar_lifesweet':1136,'avatar_money':848,'avatar_packet':848,'avatar_paving':840,'avatar_produce':848,'avatar_projectile':896,'avatar_prop':928,'avatar_seed':952,'avatar_seedhole':856,'avatar_shopkeeper':1240,'avatar_slotmachine':848,'avatar_spade':872,'avatar_spadepart':856,'avatar_surface':848,'avatar_sweet':1320,'avatar_vegetable':936,'avatar_wateringcan':872,'avatar_zzbag':864,'avatar_zzbouncerboard':840,'avatar_zzsignpost':1192,'avatar_zzstore':840,'avatar_zztoy':936,'avatar_zztrap':848,'avatar_zztrickstick':840,'background_background':744}
def tail(struct):
    """The kind's fields after its common part, retail offsets from 744."""
    out = []
    retail.ROOT = struct
    retail.layout(retail.T.by_name[struct], 0, '', out)
    # the common member is at beta 0 and flattened to 184 bytes here; find the first non common field
    rest = [(o, t, n) for o, t, n in out if 'common' not in n.split('.')]
    if not rest: return [], 0
    first = 184
    size = retail.layout(retail.T.by_name[struct], 0, '', [])[0]
    return [(o - first + 744, t, n) for o, t, n in rest], size - first + 744
if __name__ == '__main__':
    for k, s in KINDS.items():
        f, size = tail(s) if s != 'statsCommon_s' else ([], 744)
        print('%-24s %-28s predicted %5d actual %5d diff %d' % (k, s, size, SIZES[k], SIZES[k] - size))
