# How the solver finds an alternative

Give each ledger vertex a unit edge from a source. Give every bank vertex a unit edge to a sink. The eligible edges between the two sides carry their day differences. One unit of flow represents one pairing. Reverse arcs allow a later path to undo a choice.

The solver starts at zero flow. Each shortest augmenting path gives the cheapest way to raise the cardinality by one. There is no penalty threshold that would cause an expensive valid pair to be skipped. When the sink becomes unreachable, no larger matching exists.

For an arc from u to v, the reduced cost is cost + price[u] - price[v]. A path's endpoint adjustment is independent of the path, so this reweighting preserves shortest paths. Prices begin at zero. Add each Dijkstra distance capped at the sink distance to the corresponding price. The triangle inequality on reached vertices and the common cap elsewhere preserve nonnegative reduced costs. Newly reversed path arcs are tight. This permits early termination when the sink leaves the heap. Updating only reached vertices without the cap could leave edges entering that region with negative reduced cost.

Two assignments of the same size differ by a circulation, which decomposes into directed residual cycles. The price terms cancel on each cycle. Since every residual reduced cost is nonnegative, an equally cheap alternative can only use zero-cost cycles in the reweighted graph. Conversely, one such cycle gives a feasible change of unit flow at zero cost.

For a selected candidate test its reverse arc. For an unused one test its forward arc. The arc itself must be tight and its endpoints must be in the same strongly connected component of the tight graph. An iterative two-pass depth-first search computes those labels. Include both terminals because an alternative may change which row is unmatched. A breadth-first search finds a return path when a witness is requested. Flipping those arcs gives the second assignment.

For a connected network with V vertices, E arcs including terminal connections and F matches, the heap implementation costs O((F+1)(V+E) log(V+E)). Classification and a single witness take O(V+E) time and space. All costs and prices use signed 64-bit arithmetic. With at most 4,096 data vertices per component, a simple residual path has at most 4,097 arcs of absolute original cost at most INT_MAX. The source price stays zero. The sink price after each successful augmentation is that path's original cost. Other prices cannot exceed it because every increment is capped. These bounds leave room for distance arithmetic.

For background see [MIT's minimum-cost flow notes](https://courses.csail.mit.edu/6.854/18/Notes/n9-mincostflow.html) and [Tassa on allowed edges in maximum matchings](https://arxiv.org/abs/1107.4711). Weighted ties require the extra tightness condition.

## From records to edges

The CLI uses an ordered map from (currency, signed minor amount) to sorted (day, bank index) entries. A binary search locates the start of each inclusive interval. The scan then checks references and restores bank input order within a ledger row. For n total rows, w in-window comparisons and e admitted candidates, this costs O(n log n + w + e log(n+1)) time and O(n+e) storage. Reference conflicts can make w much larger than e, which is why both have limits.

The examples include a missing reference on A. Adding invoice4 on Y removes B–Y because B carries invoice9. A–X has zero day cost and remains eligible, yet using it would leave B unmatched. The higher priority on cardinality therefore makes A–X impossible in an optimum.

## Component workers

Union each candidate's endpoints using size weighting and path compression. Assign compact indices in first-edge order within each connected component. A feasible matching is a union of independent component matchings. Each component must reach its own maximum cardinality and then its own minimum cost, or improving that component alone improves the whole batch. A singleton edge is therefore forced. Isolated vertices require no network.

A relaxed atomic counter distributes parts. Its only job is allocating distinct indices. Worker writes are to disjoint decision and byte slots, and thread joins publish them before the merge. Packed bits would share storage. A failed worker captures its exception and stops new assignments. A request changes only its own component. The merge checks endpoint uniqueness, cardinality, cost and reversal of the disputed decision before exposing a witness.

Duplicate detection sorts endpoint pairs in O(e log e) time. Partitioning takes O((n+e) α(n)) amortized time with n input vertices and e edges. Sum the network costs over the nontrivial components. Total auxiliary memory stays O(n+e), including concurrently active networks. The largest serial component limits parallel speedup.
