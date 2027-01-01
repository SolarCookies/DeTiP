"""Every statspinata asset's .data from the game's pack into stats.pkl (with the index's names by aid). usage:
dumpstats.py <game folder holding Beta>"""
import sys, os, pickle
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "fx"))
import fx_assets as fa
data_dir = fa.find_data_dir(sys.argv[1])
idx = fa.AssetIndex(data_dir)
out = {}
with open(idx.pack_path, "rb") as f:
    for name in idx.names_of_type("statspinata"):
        aid = idx.aid(name)
        off = idx.offsets.get(aid)
        if off is None:
            print("missing", name); continue
        c = fa.Caff(f, off)
        info = (c.num_assets, c.num_sections, c.num_section_types, any(c.swap_reloc_counts), len(c.table2), c.num_pools)
        out[name] = (info, c.asset_data(0), c.tags)
pickle.dump((out, idx.by_aid), open("stats.pkl", "wb"))
import collections
print(len(out), collections.Counter(v[0] for v in out.values()))
