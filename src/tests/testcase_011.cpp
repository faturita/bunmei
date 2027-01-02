//  testcase_011.cpp
//  bunmei2
//
//  bunmei's TC058, ported: the check() body is verbatim; init() builds the minimal world the
//  game loop needs, bunmei2 style.  bunmei's header comment follows.
//
#include <stdio.h>
#include <string.h>
#include <cmath>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>

#include "testcase_011.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../codes.h"
#include "../dee.h"
#include "../technologies.h"
#include "../units/Unit.h"

// @Task: tech tree scaffold (technologies.{h,cpp}) -- a graph, not a tree, wired like an MLP.
// SCIENCE is invested into technologies a faction ALREADY knows (the "Frontier"); that value
// propagates forward through weighted edges, and a candidate ("Next") fires -- is discovered
// -- once sigmoid(SUM(parent.science * w) - bias) crosses TECH_FIRING_THRESHOLD. Discovery
// registers the technology's codes.h dependency code at faction scope in the DEE.
//
// Two halves, per the task ("the structure of the graph network is in README.md -- use it for
// testing, not for implementing now. Test the scaffold separately."):
//   A. the scaffold's mechanics, on a tiny 4-node graph with PINNED weights/biases so every
//      firing decision is exact and nothing depends on the random initialization. Its node
//      ids are deliberately NOT codes.h codes -- the scaffold must not assume they are.
//   B. the real README.md:307 table (70 technologies), whose codes now live in codes.h, built
//      here as TEST DATA and driven through TechTree::advance() for two factions to check the
//      graph shape, the Frontier/Next bookkeeping at scale, the DEE bridge, and per-faction
//      independence.

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;

// README.md:307's table now lives in technologies.cpp (buildDefaultTechGraph) because the
// game needs it -- this test drives THAT graph, so the two cannot drift apart. The numbers
// below are the README table's own shape.
#define README_TECH_COUNT       70
#define README_DEPENDENCY_COUNT 198

TestCase_011::TestCase_011() {}
TestCase_011::~TestCase_011() {}

int TestCase_011::number() { return 11; }

void TestCase_011::init()
{
    // The scaffold is pure logic (no map, no units), but the tester's game loop renders every
    // tick and indexes factions[coordinator.a_f_id], so a minimal world still has to exist.
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight,dimension.halfwidth);
    initTiles(tiles);

    for(int lat=map.minlat;lat<map.maxlat;lat++)
        for (int lon=map.minlon;lon<map.maxlon;lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).setVisible(0);
        }

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    factions[factions.first()]->autoPlayer = false;
    factions[factions.first()]->song = nullptr;
    initDiplomacy(diplomacy, factions.size());

    coordinator.a_f_id = factions.first();
    coordinator.v_f_id = factions.first();
}

static bool contains(const std::vector<int>& v, int id)
{
    for (int x : v) if (x == id) return true;
    return false;
}

int TestCase_011::check(int year)
{
    ticks++;
    if (isdone) return 0;
    if (ticks < 3) return 0;

    auto fail = [&](const std::string& m){ isdone = true; haspassed = false; message = m; };

    // ================= A. scaffold mechanics, pinned weights =============================
    //
    //      A(root) --> B --> D
    //          \           /
    //           `--> C ---'
    //
    // Node ids here are 1..4, NOT codes.h codes: the scaffold must work for any graph, and
    // node B carries a depCode that differs from its id to keep the two roles honest.
    {
        enum { A = 1, B = 2, C = 3, D = 4 };

        TechGraph g;
        g.addTech(A, "A");
        g.addTech(B, "B", TECH_ALPHABET);   // id 2, depCode 0x0d -- deliberately different
        g.addTech(C, "C");
        g.addTech(D, "D");
        g.setRoot(A);
        g.addEdge(A,B); g.addEdge(A,C); g.addEdge(B,D); g.addEdge(C,D);

        if (g.size() != 4)
        { fail("TechGraph::size() should be 4 after adding 4 techs."); return 0; }
        if (g.getTech(B)->depCode != TECH_ALPHABET || g.getTech(A)->depCode != TECH_NO_DEP_CODE)
        { fail("A node's depCode is independent of its graph id (and defaults to TECH_NO_DEP_CODE)."); return 0; }

        // addEdge with no factor stores the table's default weight, on the global scale.
        if (fabs(g.getWeight(A,B) - TECH_DEFAULT_WEIGHT) > 0.0001f)
        { fail("addEdge() with no factor should store exactly TECH_DEFAULT_WEIGHT."); return 0; }
        // A factor is relative to that default.
        g.addEdge(A,C);                      // duplicate, ignored -- C was already wired below
        if (fabs(g.getWeight(A,C) - TECH_DEFAULT_WEIGHT) > 0.0001f)
        { fail("A re-added edge must keep its original weight."); return 0; }

        // Depths and biases are only assigned by computeBiases(); before that a node's bias is 0.
        if (g.getBias(D) != 0.0f)
        { fail("A node's bias should be 0 until computeBiases() runs."); return 0; }
        g.computeBiases();
        if (g.getDepth(A) != 0 || g.getDepth(B) != 1 || g.getDepth(C) != 1 || g.getDepth(D) != 2)
        { fail("computeBiases() should set depth = longest path in hops from the root (A0 B1 C1 D2)."); return 0; }
        if (fabs(g.getBias(A) - 1.0f) > 0.0001f ||
            fabs(g.getBias(D) - TECH_BIAS_BASE*TECH_BIAS_BASE) > 0.0001f)
        { fail("computeBiases() should set bias = TECH_BIAS_BASE ^ depth."); return 0; }

        // Pin everything so no assertion below depends on the random initialization.
        g.setWeight(A,B, 0.5f);  g.setBias(B, 0.1f);   // fires on ~10 science in A
        g.setWeight(A,C, 0.5f);  g.setBias(C, 0.9f);
        g.setWeight(B,D, 0.5f);  g.setWeight(C,D, 0.5f); g.setBias(D, 0.1f);

        g.start();

        if (!g.isDiscovered(A) || g.isDiscovered(B) || g.isDiscovered(C) || g.isDiscovered(D))
        { fail("After start() only the root should be discovered."); return 0; }
        if (g.getFrontier().size() != 1 || g.getFrontier().count(A) != 1)
        { fail("After start() the Frontier should be exactly the root."); return 0; }
        if (g.getNext().size() != 2 || g.getNext().count(B) != 1 || g.getNext().count(C) != 1)
        { fail("After start() Next should be the root's two children."); return 0; }

        // You can only research what you already know.
        if (g.invest(B, 10))
        { fail("invest() into a non-Frontier tech must be rejected."); return 0; }
        if (g.invest(A, 0) || g.invest(A, -5))
        { fail("invest() with a non-positive amount must be rejected."); return 0; }

        // Nothing invested yet -> sigmoid(0 - bias) is well under the threshold.
        if (g.activation(B) >= TECH_FIRING_THRESHOLD)
        { fail("With no science invested nothing should be anywhere near firing."); return 0; }

        if (!g.invest(A, 10))
        { fail("invest() into the root (a Frontier tech) should be accepted."); return 0; }

        // B: sigmoid(10*0.5 - 0.1) = sigmoid(4.9) ~ 0.9926  -> fires
        // C: sigmoid(10*0.5 - 0.9) = sigmoid(4.1) ~ 0.9836  -> also fires; drop C's weight so
        //    this step promotes exactly one node and the Frontier/Next maths stays legible.
        g.setWeight(A,C, 0.0f);   // sigmoid(0 - 0.9) = 0.289
        if (fabs(g.activation(B) - techSigmoid(4.9f)) > 0.0001f)
        { fail("activation() does not match sigmoid(science*w - bias) for a single parent."); return 0; }

        std::vector<int> fired = g.step();
        if (fired.size() != 1 || fired[0] != B)
        { fail("step() should have discovered exactly B."); return 0; }
        if (!g.isDiscovered(B) || g.isDiscovered(C) || g.isDiscovered(D))
        { fail("After step() only B should have been added to the discovered set."); return 0; }
        if (g.getTech(A)->science != 0)
        { fail("B's discovery must siphon all the science of its parent A."); return 0; }
        // A still has an undiscovered child (C) so it stays; B joins the Frontier.
        if (g.getFrontier().count(A) != 1 || g.getFrontier().count(B) != 1 || g.getFrontier().size() != 2)
        { fail("After B fires the Frontier should be {A, B}."); return 0; }
        // D now fans out of B, C still fans out of A.
        if (g.getNext().size() != 2 || g.getNext().count(C) != 1 || g.getNext().count(D) != 1)
        { fail("After B fires Next should be {C, D}."); return 0; }

        // A multi-parent node sums its parents: D fires off B alone even though its other
        // parent C is still undiscovered (an undiscovered parent just contributes 0).
        if (!g.invest(B, 20))
        { fail("invest() into B should be accepted now that B is in the Frontier."); return 0; }
        float expectedD = techSigmoid(20*0.5f + 0*0.5f - 0.1f);
        if (fabs(g.activation(D) - expectedD) > 0.0001f)
        { fail("activation() does not sum over several parents as sigmoid(SUM(science*w) - bias)."); return 0; }

        fired = g.step();
        if (!contains(fired, D) || !g.isDiscovered(D))
        { fail("D should have fired from B's science alone (multi-parent sum, C contributing 0)."); return 0; }
        if (g.isDiscovered(C))
        { fail("C must NOT have been discovered -- its only edge weight was pinned to 0."); return 0; }

        // B's only child is discovered -> B leaves the Frontier. D has no children at all ->
        // it never stays in the Frontier. A still has C to reach.
        if (g.getFrontier().count(B) != 0)
        { fail("B should have been pruned from the Frontier (all of its children are discovered)."); return 0; }
        if (g.getFrontier().count(D) != 0)
        { fail("D is a leaf -- it should not remain in the Frontier."); return 0; }
        if (g.getFrontier().size() != 1 || g.getFrontier().count(A) != 1)
        { fail("The Frontier should be back to just {A} (only C is left to discover)."); return 0; }
        if (g.getNext().size() != 1 || g.getNext().count(C) != 1)
        { fail("Next should be exactly {C}."); return 0; }
        if (g.invest(B, 10))
        { fail("invest() into a tech that was pruned out of the Frontier must be rejected."); return 0; }

        // start() rewinds progress but keeps the pinned weights.
        g.start();
        if (g.isDiscovered(B) || g.getTech(A)->science != 0)
        { fail("start() should reset discovery and every node's accumulated science."); return 0; }
        if (fabs(g.getWeight(A,B) - 0.5f) > 0.0001f)
        { fail("start() must not touch weights."); return 0; }
    }

    // ================= A3. the gate: essential parents ===================================
    //   A(root) --> B, C    B, C* --> D
    {
        enum { A = 1, B = 2, C = 3, D = 4 };

        TechGraph g;
        g.addTech(A, "A"); g.addTech(B, "B"); g.addTech(C, "C"); g.addTech(D, "D");
        g.setRoot(A);
        g.addEdge(A,B); g.addEdge(A,C); g.addEdge(B,D); g.addEdge(C,D, 1.0f, true);
        g.setWeight(A,B, 0.5f); g.setWeight(A,C, 0.4f); g.setWeight(B,D, 0.5f); g.setWeight(C,D, 0.1f);
        g.start();

        g.invest(A, 20);
        std::vector<int> fired = g.step();
        if (fired.size() != 1 || fired[0] != B)
        { fail("B should fire first."); return 0; }
        if (g.isOpen(D) || g.getFrontier().count(B) != 0)
        { fail("B leads only to D, closed without its essential C: B must not be offered."); return 0; }

        // Science that B already has pushes D, and still it must not fire.
        g.getTech(B)->science = 1000000;
        if (g.activation(D) != 0.0f || !g.step().empty())
        { fail("No amount of science discovers D while its essential parent is unknown."); return 0; }

        g.invest(A, 20);
        fired = g.step();
        if (!contains(fired, C) || !g.isOpen(D))
        { fail("C should fire, and open D."); return 0; }
        if (!contains(fired, D) && !contains(g.step(), D))
        { fail("Once C is known, the science that waited in B discovers D."); return 0; }

        // The same without the waiting science: B is offered again when C opens D.
        g.start();
        g.invest(A, 20); g.step();
        g.invest(A, 20); g.step();
        if (!g.isDiscovered(C) || g.isDiscovered(D) || g.getFrontier().count(B) != 1 || g.getFrontier().count(C) != 1)
        { fail("With C known, both B and C lead to D: B must come back to the Frontier."); return 0; }

        // The game's graph: Construction never comes without Masonry.
        TechGraph real = buildDefaultTechGraph();
        real.start();
        for (int t : real.getTechIds())
            if (t != TECH_MASONRY && t != TECH_CONSTRUCTION)
            { real.getTech(t)->discovered = true; real.getTech(t)->science = 1000000; }
        real.getTech(TECH_MINING)->science = 0;
        real.rebuildFrontier();
        if (!real.step().empty())
        { fail("Knowing everything else must not discover Construction without Masonry."); return 0; }
        real.invest(TECH_MINING, 1000000);
        real.step(); real.step();
        if (!real.isDiscovered(TECH_MASONRY) || !real.isDiscovered(TECH_CONSTRUCTION))
        { fail("With Masonry known, Construction can be discovered."); return 0; }
    }

    // ================= A2. winner takes all ==============================================
    {
        enum { A = 1, B = 2, C = 3, D = 4, E = 5 };

        // A feeds B and C, both over the threshold with the same 20 SCIENCE; C is the stronger.
        // D hangs off B and C.  E hangs off A too, too weak to fire.
        TechGraph g;
        g.addTech(A, "A"); g.addTech(B, "B"); g.addTech(C, "C"); g.addTech(D, "D"); g.addTech(E, "E");
        g.setRoot(A);
        g.addEdge(A,B); g.addEdge(A,C); g.addEdge(A,E); g.addEdge(B,D); g.addEdge(C,D);
        g.setWeight(A,B, 0.3f); g.setWeight(A,C, 0.5f); g.setWeight(A,E, 0.0f);
        g.setWeight(B,D, 0.5f); g.setWeight(C,D, 0.5f);
        g.start();

        g.invest(A, 20);
        if (g.activation(B) < TECH_FIRING_THRESHOLD || g.activation(C) < TECH_FIRING_THRESHOLD)
        { fail("B and C should both be over the threshold before the step."); return 0; }
        std::vector<int> fired = g.step();
        if (fired.size() != 1 || fired[0] != C)
        { fail("Only the strongest candidate (C) should fire: it takes all the science they shared."); return 0; }
        if (!g.step().empty())
        { fail("Nothing is left in A: B must not fire the next year for free."); return 0; }

        // B has to be paid again.
        g.invest(A, 20);
        fired = g.step();
        if (fired.size() != 1 || fired[0] != B)
        { fail("A second investment in A should discover B."); return 0; }

        // D drains BOTH of its parents, and nothing else.
        g.invest(A, 3); g.invest(B, 10); g.invest(C, 10);
        fired = g.step();
        if (fired.size() != 1 || fired[0] != D || g.getTech(B)->science != 0 || g.getTech(C)->science != 0)
        { fail("D's discovery must put all of its parents back to zero."); return 0; }
        if (g.getTech(A)->science != 3)
        { fail("A is not a parent of D: its science must stay."); return 0; }
    }

    // ================= B. the README.md:307 graph, end to end ============================
    {
        // codes.h carries the whole README table, so its own bookkeeping must line up.
        if (TECH_COUNT != README_TECH_COUNT)
        {
            char buf[160];
            snprintf(buf,sizeof(buf),"codes.h says TECH_COUNT=%d but README.md lists %d technologies.",
                     (int)TECH_COUNT, README_TECH_COUNT);
            fail(buf); return 0;
        }
        if (TECH_ROOT != TECH_LANGUAGE)
        { fail("codes.h TECH_ROOT should be TECH_LANGUAGE."); return 0; }

        // The graph the GAME ships (technologies.cpp), not a copy of it.
        TechGraph readme = buildDefaultTechGraph();

        if (readme.size() != README_TECH_COUNT)
        {
            char buf[160];
            snprintf(buf,sizeof(buf),"buildDefaultTechGraph() should build %d nodes, built %d.",
                     README_TECH_COUNT, readme.size());
            fail(buf); return 0;
        }
        if (readme.getRoot() != TECH_LANGUAGE)
        { fail("Language must be the root of the README graph."); return 0; }

        // Every codes.h technology is present exactly once, carries its own code as its
        // depCode, and the wiring matches the README table's dependency count.
        int edges = 0;
        for (int code = TECH_FIRST; code <= TECH_LAST; code++)
        {
            const Tech* t = readme.getTech(code);
            if (t == nullptr || t->depCode != code)
            {
                char buf[160];
                snprintf(buf,sizeof(buf),"technology 0x%02x is missing from the graph or does not carry its own code as depCode.", code);
                fail(buf); return 0;
            }
            edges += (int)t->inputs.size();
        }
        if (edges != README_DEPENDENCY_COUNT)
        {
            char buf[160];
            snprintf(buf,sizeof(buf),"README.md declares %d dependencies but the graph wired %d edges.",
                     README_DEPENDENCY_COUNT, edges);
            fail(buf); return 0;
        }
        if (readme.getTech(TECH_MILITARY_TRADITION)->inputs.size() != 7)
        { fail("Military Tradition should have 7 parents per the README table."); return 0; }
        if (std::string(readme.getTech(TECH_FUSION)->name) != "Fusion" || readme.getTech(TECH_FUSION)->inputs.size() != 3 ||
            readme.getWeight(TECH_NUCLEAR_ENERGY, TECH_FUSION) <= readme.getWeight(TECH_COMPUTERS, TECH_FUSION))
        { fail("Fusion comes from Computers, Nuclear Energy (the most) and Atomic Theory."); return 0; }
        if (readme.getTech(TECH_LANGUAGE)->inputs.size() != 0)
        { fail("Language is the root -- it should have no parents."); return 0; }

        // README.md's per-dependency weights, normalized: the table's factors are a
        // technology's dependencies RELATIVE to each other, so each edge stores its SHARE of
        // TECH_DEFAULT_WEIGHT (normalizeWeights()). testcase_063 owns that rule; what matters
        // here is that the game's graph is actually built through it.
        if (fabs(readme.getWeight(TECH_LANGUAGE, TECH_HUNTING) - TECH_DEFAULT_WEIGHT) > 0.0001f)
        { fail("Hunting depends on Language alone: that edge is the whole fan-in, TECH_DEFAULT_WEIGHT."); return 0; }
        // Archery is Fishing (0.8) + Hunting (0.7): shares of 1.5, not 0.8 and 0.7 outright.
        if (fabs(readme.getWeight(TECH_FISHING, TECH_ARCHERY) - (0.8f/1.5f)*TECH_DEFAULT_WEIGHT) > 0.0001f)
        { fail("Fishing -> Archery should store 0.8/1.5 of TECH_DEFAULT_WEIGHT, its share of Archery's fan-in."); return 0; }
        // Music is the widest fan-in in the table (0.4 + 0.2 + 0.3 + 0.5 + 1.0 = 2.4), so its
        // (0.2) dependency ends up the smallest weight in the whole graph.
        if (fabs(readme.getWeight(TECH_MATHEMATICS, TECH_MUSIC) - (0.2f/2.4f)*TECH_DEFAULT_WEIGHT) > 0.0001f)
        { fail("Mathematics -> Music should store 0.2/2.4 of TECH_DEFAULT_WEIGHT."); return 0; }
        // Every weight must be a share OF the default -- nothing above it, nothing at zero.
        for (int code = TECH_FIRST; code <= TECH_LAST; code++)
            for (const TechEdge& e : readme.getTech(code)->inputs)
                if (e.weight <= 0.0f || e.weight > TECH_DEFAULT_WEIGHT + 0.0001f)
                {
                    char buf[160];
                    snprintf(buf,sizeof(buf),"edge 0x%02x -> 0x%02x has weight %.4f, outside (0, TECH_DEFAULT_WEIGHT].",
                             e.from, code, e.weight);
                    fail(buf); return 0;
                }
        // ...and every technology's whole fan-in is worth exactly TECH_DEFAULT_WEIGHT.
        for (int code = TECH_FIRST; code <= TECH_LAST; code++)
        {
            const Tech* t = readme.getTech(code);
            if (t->inputs.empty())
                continue;                       // the root
            float sum = 0.0f;
            for (const TechEdge& e : t->inputs)
                sum += e.weight;
            if (fabs(sum - TECH_DEFAULT_WEIGHT) > 0.0001f)
            {
                char buf[160];
                snprintf(buf,sizeof(buf),"'%s' fan-in sums to %.4f, not TECH_DEFAULT_WEIGHT (%.4f).",
                         t->name.c_str(), sum, TECH_DEFAULT_WEIGHT);
                fail(buf); return 0;
            }
        }

        // Depth, and the bias that rides on it.
        if (readme.getDepth(TECH_LANGUAGE) != 0)
        { fail("The root technology sits at depth 0."); return 0; }
        if (readme.getDepth(TECH_HUNTING) != 1 || readme.getDepth(TECH_ARCHERY) != 3)
        { fail("Hunting is one hop from Language, Archery three (Hunting -> Fishing -> Archery)."); return 0; }
        if (readme.getDepth(TECH_INDUSTRIALIZATION) != 16)
        { fail("Industrialization should sit 16 hops out."); return 0; }
        // Depth is still the LONGEST path, not the shortest: Military Tradition has Literature
        // (3 hops) among its parents but sits at 15. It is what computeBiases() scales the bias
        // by (TECH_BIAS_BASE ^ depth), so it prices the technology.
        if (readme.getDepth(TECH_MILITARY_TRADITION) != 15)
        { fail("Military Tradition's depth is its LONGEST path (15), not its shortest (4)."); return 0; }
        for (int code = TECH_FIRST; code <= TECH_LAST; code++)
        {
            const Tech* t = readme.getTech(code);
            float expected = powf(TECH_BIAS_BASE, (float)t->depth);
            if (fabs(t->bias - expected) > 0.001f * expected + 0.0001f)
            {
                char buf[160];
                snprintf(buf,sizeof(buf),"'%s' (depth %d) has bias %.3f, expected TECH_BIAS_BASE^depth = %.3f.",
                         t->name.c_str(), t->depth, t->bias, expected);
                fail(buf); return 0;
            }
        }
        // So the threshold climbs with depth by exactly TECH_BIAS_BASE per hop: a deep
        // technology (Industrialization, 16) against a depth-1 one (Hunting).
        {
            float ratio = readme.getBias(TECH_INDUSTRIALIZATION) / readme.getBias(TECH_HUNTING);
            float expected = powf(TECH_BIAS_BASE, (float)(readme.getDepth(TECH_INDUSTRIALIZATION) - readme.getDepth(TECH_HUNTING)));
            if (fabs(ratio - expected) > 0.001f * expected)
            {
                char buf[160];
                snprintf(buf,sizeof(buf),"Industrialization's bias is %.3fx Hunting's, expected TECH_BIAS_BASE^15 = %.3fx.", ratio, expected);
                fail(buf); return 0;
            }
        }

        // Two factions, each with its own copy of the graph (same weights -- they are data now;
        // what diverges is what each faction invests in).
        DependencyEvaluationEngine techdee;
        TechTree tree;
        tree.reset(2, readme);

        if (tree.factionCount() != 2)
        { fail("TechTree::reset(2, ...) should build two graphs."); return 0; }
        if (!tree.graph(0).isDiscovered(TECH_LANGUAGE) || !tree.graph(1).isDiscovered(TECH_LANGUAGE))
        { fail("Every faction must start knowing the root technology."); return 0; }
        if (tree.graph(0).isDiscovered(TECH_ALPHABET))
        { fail("A faction should start with the root only."); return 0; }

        // Turns 1 to 3: however much SCIENCE goes into Language, one child fires per turn, the
        // strongest first. Hunting and Alphabet weigh the same (table order); Mining, which also
        // depends on Hunting, is weaker, although 1000 SCIENCE saturates all three sigmoids.
        std::unordered_map<int,int> plan;
        plan[TECH_LANGUAGE] = 1000;
        std::vector<int> got;
        for (int child : {TECH_HUNTING, TECH_ALPHABET, TECH_MINING})
        {
            got = tree.advance(0, plan, techdee);
            if (got.size() != 1 || got[0] != child)
            { fail("1000 SCIENCE in Language should discover exactly one child per turn: Hunting, Alphabet, Mining."); return 0; }
        }
        if (tree.graph(0).isDiscovered(TECH_WRITING))
        { fail("Writing is two layers deep -- it must not fire yet."); return 0; }
        if (tree.graph(0).isDiscovered(TECH_AGRICULTURE) || tree.graph(0).isDiscovered(TECH_MASONRY))
        { fail("Agriculture and Masonry hang off Hunting/Mining now, not off the root -- not yet."); return 0; }

        // Discovery activated the codes.h dependency codes, at FACTION scope -- which is what
        // the gated BuildableFactories (Granary/Barracks/Chariot/...) actually read.
        if (!techdee.verifyDep(factionContext(0), TECH_HUNTING) ||
            !techdee.verifyDep(factionContext(0), TECH_ALPHABET) ||
            !techdee.verifyDep(factionContext(0), TECH_MINING))
        { fail("A discovered technology must register its codes.h code in the DEE at faction scope."); return 0; }
        if (techdee.verifyDep(factionContext(0), TECH_INDUSTRIALIZATION))
        { fail("Industrialization is undiscovered -- its dep code must NOT be registered."); return 0; }

        // Frontier bookkeeping at scale: Language is spent (every child known), while the
        // children it just handed over all still lead somewhere.
        if (tree.graph(0).getFrontier().count(TECH_LANGUAGE) != 0)
        { fail("Language should leave the Frontier once all of its children are discovered."); return 0; }
        if (tree.graph(0).getFrontier().count(TECH_MINING) != 1 ||
            tree.graph(0).getFrontier().count(TECH_HUNTING) != 1)
        { fail("Mining and Hunting have undiscovered children -- they belong in the Frontier."); return 0; }
        if (tree.graph(0).getFrontier().count(TECH_ALPHABET) != 1)
        { fail("Alphabet still has undiscovered children -- it belongs in the Frontier."); return 0; }
        if (tree.graph(0).getNext().count(TECH_WRITING) != 1)
        { fail("Writing fans out of Alphabet -- it should be a Next candidate."); return 0; }

        // Then pour into Alphabet: everything reachable from it in one hop fires, one per turn.
        plan.clear();
        plan[TECH_ALPHABET] = 1000;
        std::vector<int> all;
        for (int turn = 0; turn < 8; turn++)
        {
            got = tree.advance(0, plan, techdee);
            if (got.size() > 1)
            { fail("All the SCIENCE is in Alphabet: at most one discovery per turn."); return 0; }
            all.insert(all.end(), got.begin(), got.end());
        }
        if (!contains(all,TECH_WRITING) || !contains(all,TECH_MATHEMATICS) || !contains(all,TECH_MAP_MAKING))
        { fail("Feeding Alphabet should have discovered Writing, Mathematics and Map Making."); return 0; }
        if (!techdee.verifyDep(factionContext(0), TECH_WRITING) ||
            !techdee.verifyDep(factionContext(0), TECH_MAP_MAKING))
        { fail("Alphabet's discoveries did not reach the DEE."); return 0; }

        // Investing into something the faction does not know is a no-op, not a discovery.
        plan.clear();
        plan[TECH_INDUSTRIALIZATION] = 100000;
        got = tree.advance(0, plan, techdee);
        if (contains(got, TECH_INDUSTRIALIZATION) || tree.graph(0).isDiscovered(TECH_INDUSTRIALIZATION))
        { fail("SCIENCE poured into an undiscovered tech must be ignored, not shortcut a discovery."); return 0; }

        // The whole table can be researched: a third faction feeds its whole Frontier every year.
        {
            TechTree full;
            full.reset(1, readme);
            DependencyEvaluationEngine fulldee;
            for (int turn = 0; turn < 200 && !full.graph(0).getFrontier().empty(); turn++)
            {
                std::unordered_map<int,int> everything;
                for (int id : full.graph(0).getFrontier()) everything[id] = 1000;
                full.advance(0, everything, fulldee);
            }
            for (int code = TECH_FIRST; code <= TECH_LAST; code++)
                if (!full.graph(0).isDiscovered(code) || (code != TECH_ROOT && !fulldee.verifyDep(factionContext(0), code)))
                { fail("Every technology, Fusion included, must be reachable by research."); return 0; }
        }

        // One graph per faction: faction 1 was never researched, so it still knows only the root.
        if (tree.graph(1).isDiscovered(TECH_ALPHABET) || tree.graph(1).isDiscovered(TECH_HUNTING))
        { fail("Faction 1 must not inherit faction 0's discoveries -- one graph per faction."); return 0; }
        if (techdee.verifyDep(factionContext(1), TECH_ALPHABET))
        { fail("Faction 0's discoveries must not register against faction 1's context."); return 0; }
    }

    isdone = true;
    haspassed = true;
    return 0;
}

std::string TestCase_011::title()
{
    return std::string("Tech tree scaffold (technologies.{h,cpp}): MLP-style tech GRAPH -- invest SCIENCE into Frontier techs, sigmoid(SUM(science*w)-bias) fires Next techs, Frontier/Next bookkeeping, and discovery registers the codes.h dep code at faction scope. Driven with the graph the game ships (buildDefaultTechGraph), whose codes live in codes.h.");
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_011();
}
