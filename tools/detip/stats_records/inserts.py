# The actors' retail inserts: 8 bytes after the attributes (the effects' scale and the float icon's height, before the
# hit triangle stage 1 reads at +1432) and 16 after the avatar viewer (the
# accessory shop's own offset, avatarViewerOverrides.accessoryViewportOffsetParams: added to the emitted record and
# its member list by hand, marked unnamed there, as the installed jsons hold it in their unnamed runs).
for k in ('actor_animal', 'actor_helper'):
    INSERTS[k] = [(1424, 8), (1612, 16)]
