# Passa as medidas das folhas para data/tracks.json
from caminhos import DADOS, OUT_JSON
import json, re, sys

p = DADOS + "tracks.json"
s = open(p).read()
for pid in sys.argv[1:]:
    j = json.load(open(OUT_JSON % pid))
    s = re.sub(r'("id": "%s",)\n      "depth": \{.*?\n      \},' % pid, r"\1", s, flags=re.S)
    txt = '\n      "depth": {\n        "tile": %s,\n        "lamps": %s,\n        "layers": [\n%s\n        ]\n      },' % (
        j["tile"],
        json.dumps(j["lamps"]),
        ",\n".join("          " + json.dumps(l) for l in j["layers"]),
    )
    k = s.index('"id": "%s",' % pid) + len('"id": "%s",' % pid)
    s = s[:k] + txt + s[k:]
json.loads(s)
open(p, "w").write(s)
