#ifndef TECHNOLOGIES_H
#define TECHNOLOGIES_H

#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>

#include "dee.h"

// Tech "tree" scaffold (README.md, "Science").
//
// It is NOT a tree: it is a directed acyclic GRAPH wired like a multilayered perceptron.
// Every node is one technology; every edge (parent -> child) carries a weight. A node also
// carries a bias. Instead of picking the advance you want, a faction pours its accumulated
// SCIENCE into technologies it ALREADY knows, and that investment propagates forward:
//
//      activation(t) = sigmoid( SUM over parents p of ( science(p) * w(p,t) ) - bias(t) )
//
// (equation 1 in the task). Some parents are ESSENTIAL (the * of the table) and work as a gate:
// while one of them is unknown the activation is 0, whatever the science in the others, which
// still accumulates (Construction never comes without Masonry). When that activation crosses TECH_FIRING_THRESHOLD the
// technology fires -- it is discovered, and its codes.h dependency code is registered in the
// Dependency Evaluation Engine at FACTION scope, which is what unlocks buildables.
//
// A discovery is paid for: it siphons ALL the science accumulated in its parents, which go back
// to zero. Candidates of the same turn compete (winner takes all): the strongest activation
// fires first and the rest are evaluated again with what is left. So two technologies only
// fire in the same turn when each one has enough science of its own.
//
// Three sets drive a turn:
//   discovered -- everything the faction knows. ROOT ("Language") starts discovered.
//   Frontier   -- the discovered techs that still have at least one undiscovered child that is
//                 open (all of its essential parents are known).
//                 SCIENCE can ONLY be invested into these (you cannot research what you do
//                 not know yet). A discovered tech whose children are all discovered (or
//                 that has no children at all) is dropped from the Frontier.
//   Next       -- the undiscovered techs fanning out of the Frontier: this turn's candidates.
//                 A Next tech that fires is moved into the Frontier.
//
// The TechGraph/TechTree machinery itself carries no technology data -- a graph is built by
// the caller through addTech/addEdge, so a test can use any shape it likes. The GAME's graph
// (README.md's tech table) is buildDefaultTechGraph() at the bottom of this header.
//
// There is one TechGraph per faction (TechTree below owns them). They are identical copies --
// the weights and biases come from the table, not from chance -- so what makes two
// civilizations diverge is purely WHAT THEY INVEST IN, which is the design README.md asks for.

// Weights and biases are DATA, not random: README.md's "Science" table gives every dependency
// a factor. Those factors are RELATIVE, not absolute -- a technology's incoming weights are a
// CONVEX combination (normalizeWeights() below), so what the table says about a dependency is
// how much it matters COMPARED TO THE OTHER DEPENDENCIES OF THE SAME TECHNOLOGY:
//
//     w(p,t) = TECH_DEFAULT_WEIGHT * factor(p,t) / SUM over parents q of factor(q,t)
//
// so SUM over parents of w = TECH_DEFAULT_WEIGHT, for every technology. Banking depends on
// Currency (0.9), Code of Laws (0.9) and Education (1.0): Education matters most, but its
// share is 1.0/2.8 = 0.357 of the whole, not an independent 1.0. Note the corollary -- a
// technology with a SINGLE dependency normalizes to 1.0 whatever the table's factor says.
//
// TECH_DEFAULT_WEIGHT is the one global magnitude knob: it is what a node's whole incoming
// fan-in is worth, so changing it rescales every weight at once without disturbing any of
// their relative structure.
//
// TECH_BIAS_BASE sets the per-node threshold: bias(j) = TECH_BIAS_BASE ^ depth(j), where depth
// is the longest path in hops from the root. At 1.0 the bias is FLAT and depth prices nothing;
// above it a technology costs more the further out it sits, which is what makes the late ones
// need a large population.
//
// Firing needs sigmoid(SUM(science*w) - bias) >= TECH_FIRING_THRESHOLD, i.e.
//     SUM(science*w) >= logit(threshold) + bias = 4.595 + TECH_BIAS_BASE^depth
// Fed evenly through ALL of its parents that is 119 SCIENCE for Hunting, 182 for Construction,
// 635 for Gunpowder, 2527 for Industrialization and 19979 for Fusion; poured into one parent
// only it costs that / the parent's share. So breadth is rewarded and tunnelling is priced,
// which is what the Frontier design wants. `tools/techtable.py costs` prints them all.
// @NOTE: Tuned with simulate (2027-01-02, 3 seeds): the leader knows every technology by about
//   year -2000 (it was -3100 with 0.9 and 1.1). With 1.4 some games stall around 20 technologies.
const float TECH_DEFAULT_WEIGHT   = 0.05f;
const float TECH_BIAS_BASE        = 1.35f;
const float TECH_FIRING_THRESHOLD = 0.99f;

// A node that unlocks nothing in the Dependency Evaluation Engine. Real nodes carry one of
// codes.h's TECH_* codes, which ARE the README.md technology codes -- so for the game's graph
// Tech::id and Tech::depCode hold the same number. They stay two separate fields because the
// scaffold does not require it: a graph may use any node ids it likes (see testcase_058's
// small pinned-weight graph), and a node may legitimately gate nothing (TECH_NO_DEP_CODE).
const int TECH_NO_DEP_CODE = 0;

float techSigmoid(float x);

// One incoming edge: the parent feeding this node, and the weight on that connection.
struct TechEdge
{
    int   from = 0;
    float weight = 0.0f;
    bool  essential = false;     // without this parent the node never fires
};

class Tech
{
public:
    int         id = 0;                        // node id in this graph (codes.h TECH_* for the game's graph)
    std::string name;
    int         depCode = TECH_NO_DEP_CODE;    // codes.h TECH_* registered in the DEE on discovery

    int   science    = 0;                      // SCIENCE invested INTO this node, zeroed when a child is discovered
    bool  discovered = false;
    float bias       = 0.0f;                   // threshold to overcome; set by computeBiases()
    int   depth      = 0;                      // longest path in hops from the root

    std::vector<TechEdge> inputs;              // parents (with their weights)
    std::vector<int>      outputs;             // fan-out: children this node feeds
};

class TechGraph
{
public:
    TechGraph();

    // ---- graph construction -------------------------------------------------------------
    // Adds a node. `id` is the caller's technology code; re-adding an existing id is ignored.
    void addTech(int id, const char* name, int depCode = TECH_NO_DEP_CODE);
    // Wires parent -> child. `factor` is README.md's per-dependency weight, where 1.0 is the
    // default -- the edge stores factor * TECH_DEFAULT_WEIGHT. Both nodes must already exist;
    // a duplicate edge is ignored. An `essential` parent has to be known for the child to fire.
    void addEdge(int fromId, int toId, float factor = 1.0f, bool essential = false);
    // The one technology every faction starts with ("Language").
    void setRoot(int id);
    int  getRoot() const;

    // Walks the graph from the root and gives every node depth = its longest path in hops and
    // bias = TECH_BIAS_BASE ^ depth. Call once the graph is fully wired (buildDefaultTechGraph
    // does); a caller that pins its own biases with setBias() should not call it afterwards.
    void computeBiases();

    // Turns every node's incoming weights into a CONVEX combination: they keep their relative
    // proportions but are rescaled to sum to TECH_DEFAULT_WEIGHT (see the note at the top of
    // this header). A node with no parents, or one whose weights sum to 0, is left alone.
    // Call once the graph is fully wired; addEdge() stores the RAW factor, so a caller that
    // wants the table's factors taken literally simply never calls this.
    void normalizeWeights();

    int getDepth(int id) const;

    // Resets all progress: only the root is discovered, every node's science is 0, and the
    // Frontier/Next sets are seeded from the root. Weights and biases are left alone.
    void start();

    // ---- state --------------------------------------------------------------------------
    bool isDiscovered(int id) const;
    const std::unordered_set<int>& getFrontier() const;
    const std::unordered_set<int>& getNext() const;
    // The Frontier in graph insertion order. The set itself is unordered, so anything that
    // maps a position back to a technology (the research selector dialog) must use this.
    std::vector<int> getFrontierOrdered() const;

    Tech*       getTech(int id);
    const Tech* getTech(int id) const;
    std::vector<int> getTechIds() const;        // in insertion order
    int size() const;

    // ---- one turn -----------------------------------------------------------------------
    // Pours `amount` SCIENCE into a Frontier technology. Rejected (returns false) for a node
    // that is not in the Frontier -- you can only invest in what you already know. Investment
    // can be split across several Frontier nodes by calling this more than once.
    bool invest(int id, int amount);

    // Recomputes every Next candidate, promotes the ones that fire into the Frontier (strongest
    // first, each one zeroing the science of its parents), then
    // prunes Frontier nodes that have nothing left to discover and rebuilds Next.
    // Returns the ids discovered by this call (empty if none fired).
    std::vector<int> step();

    // Rebuilds the Frontier and Next sets from the nodes' `discovered` flags alone. Used when
    // progress is restored from a savegame by setting those flags directly (savegame.cpp):
    // only what each faction KNOWS is persisted, everything derived is recomputed here.
    void rebuildFrontier();

    // All the essential parents of the node are known.
    bool isOpen(int id) const;

    // sigmoid( SUM(parent.science * w) - bias ). 0 for an unknown id, or one that is not open.
    float activation(int id) const;
    // The same before the sigmoid, which rounds to 1 from about 17 on: compare candidates with this.
    float netInput(int id) const;

    // ---- tuning / testing hooks ---------------------------------------------------------
    float getWeight(int fromId, int toId) const;
    bool  setWeight(int fromId, int toId, float w);
    float getBias(int id) const;
    bool  setBias(int id, float b);

private:
    std::unordered_map<int, Tech> techs;
    std::vector<int> order;                    // insertion order, so iteration is stable
    int root = 0;

    std::unordered_set<int> frontier;
    std::unordered_set<int> next;

    bool hasUndiscoveredChild(int id) const;
    void rebuildNext();
    void pruneFrontier();
};

// One graph per faction, plus the bridge into the Dependency Evaluation Engine: whenever a
// technology is discovered its depCode is registered at factionContext(factionId), which is
// what the BuildableFactory dependency gates read.
class TechTree
{
public:
    // Gives every faction its own copy of `prototype`, reset to "only the root is known".
    void reset(int factionCount, const TechGraph& prototype);

    // One more faction (a new civilization arose): its graph is `prototype`, reset to "only
    // the root is known". Ids are continuous, so it becomes faction factionCount().
    void addFaction(const TechGraph& prototype);

    int  factionCount() const;
    TechGraph&       graph(int factionId);
    const TechGraph& graph(int factionId) const;

    // ---- research target: the ONE technology a faction is currently pouring SCIENCE into --
    // 0 when nothing is selected.
    int  getResearchTarget(int factionId) const;
    // Accepted only for a technology currently in that faction's Frontier (you can only
    // research what you already know). Returns false otherwise, leaving the target alone.
    bool setResearchTarget(int factionId, int techId);
    // True when the faction has no usable target -- it never picked one, or the one it had
    // dropped out of the Frontier because everything that technology led to is now known.
    // That is the moment to ask the player again.
    bool needsResearchTarget(int factionId) const;
    // Sets the banked SCIENCE directly. Only for restoring a savegame -- normal play goes
    // through advance(), which banks and spends on its own.
    void setPendingScience(int factionId, int science);

    // SCIENCE handed to advance() while the faction had no valid target -- e.g. the player has
    // not answered the selector yet. It is held here and spent whole on the next investment,
    // so a year's research is never silently thrown away while the dialog is open.
    int  getPendingScience(int factionId) const;

    // One research turn for one faction: `investments` is (techId -> SCIENCE) for this turn
    // (all of it must land on Frontier nodes; anything else is ignored), then the graph is
    // stepped and every newly discovered technology's depCode is registered in `dee`.
    // Returns the ids discovered this turn.
    std::vector<int> advance(int factionId,
                             const std::unordered_map<int,int>& investments,
                             DependencyEvaluationEngine& dee);
    // The same, pouring a year's SCIENCE into whatever the faction currently has selected.
    std::vector<int> advance(int factionId, int science, DependencyEvaluationEngine& dee);

    // Discovers technology `techId` (a codes.h TECH_*) for the faction at once, its parents
    // known or not (the /discover command), and registers its depCode in `dee`. False for an
    // unknown faction or technology, or one already discovered.
    bool discover(int factionId, int techId, DependencyEvaluationEngine& dee);

private:
    std::vector<TechGraph> graphs;
    std::vector<int>       targets;      // per faction, 0 = nothing selected
    std::vector<int>       pending;      // per faction, SCIENCE banked awaiting a target
};

// The README.md "Science" table as a graph: every technology in codes.h (TECH_FIRST..TECH_LAST)
// wired by the dependencies that table declares, rooted at TECH_ROOT (Language). This is the
// one place the game's technology data lives.
TechGraph buildDefaultTechGraph();

// Shared game/simulation setup: builds the default graph, gives every faction its own copy
// with only the root discovered, and registers the root's dependency code for each of them
// (every faction starts knowing Language). gamekernel.cpp and simulate.cpp both call this --
// it lives here because gamekernel.cpp is not linked into the simulator.
void initTechnologies(TechTree& tree, int factionCount, DependencyEvaluationEngine& dee);

// A faction that arose during the game: gives it the default graph (knowing only the root,
// registered in the DEE too) exactly as initTechnologies() does for the starting ones.
// Faction ids are continuous, so factionId must be tree.factionCount().
void addFactionTechnologies(TechTree& tree, int factionId, DependencyEvaluationEngine& dee);

#endif // TECHNOLOGIES_H
