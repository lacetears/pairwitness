"""Independent reference for generated date graphs, including forced decisions."""
import json
from pathlib import Path
import random
import subprocess
import sys
import tempfile

import networkx as nx


def optimum(g):
    chosen = nx.max_weight_matching(g, maxcardinality=True)
    return len(chosen), sum(g[u][v]["weight"] for u,v in chosen)


gen = random.Random(842)
checks = 0
with tempfile.TemporaryDirectory() as directory:
    for trial in range(30):
        paths = []
        for prefix in ("a", "b"):
            path = Path(directory, prefix)
            paths.append(str(path))
            with path.open("w") as f:
                f.write("id,currency,amount_minor,date,reference\n")
                for i in range(gen.randint(6,13)):
                    f.write(f"{prefix}{i},USD,8,2026-02-{gen.randint(1,10):02d},\n")
        r = json.loads(subprocess.check_output([sys.argv[1], *paths]))
        g = nx.Graph()
        for edge in r["pairs"]:
            g.add_edge(edge["left"],edge["right"],weight=-edge["days"])
        score = optimum(g)
        if score != (r["matched"], -r["cost_days"]):
            raise RuntimeError(f"objective mismatch in trial {trial}")
        for e in r["pairs"]:
            h = g.copy()
            u,v = e["left"],e["right"]
            if e["selected"]:
                h.remove_edge(u,v)
                other = optimum(h)
                fixed = "always"
            else:
                h.remove_nodes_from([u,v])
                count,weight = optimum(h)
                other = count+1,weight-e["days"]
                fixed = "never"
            expected = "sometimes" if score == other else fixed
            if other > score or e["status"] != expected:
                raise RuntimeError(f"wrong classification in trial {trial} for {u} {v}")
            checks += 1
print(f"NetworkX {nx.__version__} agreed on 30 objectives and {checks} edge classes")
