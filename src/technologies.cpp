#include <cmath>
#include <limits>

#include "technologies.h"

float techSigmoid(float x)
{
    return 1.0f / (1.0f + expf(-x));
}

TechGraph::TechGraph()
{
}

void TechGraph::addTech(int id, const char* name, int depCode)
{
    if (techs.find(id) != techs.end())
        return;

    Tech t;
    t.id      = id;
    t.name    = name;
    t.depCode = depCode;

    techs[id] = t;
    order.push_back(id);
}

void TechGraph::addEdge(int fromId, int toId, float factor, bool essential)
{
    auto from = techs.find(fromId);
    auto to   = techs.find(toId);
    if (from == techs.end() || to == techs.end() || fromId == toId)
        return;

    for (const TechEdge& e : to->second.inputs)
        if (e.from == fromId)
            return;                       // already wired

    TechEdge e;
    e.from   = fromId;
    e.weight = factor * TECH_DEFAULT_WEIGHT;      // README.md's factor, on the global scale
    e.essential = essential;
    to->second.inputs.push_back(e);

    from->second.outputs.push_back(toId);
}

void TechGraph::setRoot(int id)
{
    root = id;
}

int TechGraph::getRoot() const
{
    return root;
}

void TechGraph::computeBiases()
{
    for (int id : order)
        techs[id].depth = 0;

    bool changed = true;
    int guard = (int)order.size() + 1;
    while (changed && guard-- > 0)
    {
        changed = false;
        for (int id : order)
        {
            Tech& t = techs[id];
            if (t.inputs.empty())
                continue;

            int deepest = 0;
            for (const TechEdge& e : t.inputs)
            {
                auto p = techs.find(e.from);
                if (p != techs.end() && p->second.depth + 1 > deepest)
                    deepest = p->second.depth + 1;
            }
            if (deepest != t.depth)
            {
                t.depth = deepest;
                changed = true;
            }
        }
    }

    for (int id : order)
        techs[id].bias = powf(TECH_BIAS_BASE, (float)techs[id].depth);
}

// README.md's factors are RELATIVE: what a dependency is worth is its share of everything the
// technology depends on. So each node's incoming weights are rescaled to sum to
// TECH_DEFAULT_WEIGHT while keeping their proportions -- a convex combination.
//
// Two consequences worth remembering. A node with one parent always ends at exactly
// TECH_DEFAULT_WEIGHT no matter what factor the table gave that edge, and a node with many
// parents gives each of them a smaller share, so pouring SCIENCE into one parent of a
// six-dependency technology moves it far less than into the only parent of a one-dependency
// one. That, rather than depth, is what prices a technology now.
void TechGraph::normalizeWeights()
{
    for (int id : order)
    {
        Tech& t = techs[id];

        float sum = 0.0f;
        for (const TechEdge& e : t.inputs)
            sum += e.weight;

        if (sum <= 0.0f)
            continue;                      // the root, or a node whose edges are all zero

        for (TechEdge& e : t.inputs)
            e.weight = TECH_DEFAULT_WEIGHT * (e.weight / sum);   // A lone parent is exactly 1: ties stay ties.
    }
}

int TechGraph::getDepth(int id) const
{
    auto it = techs.find(id);
    return it == techs.end() ? 0 : it->second.depth;
}

void TechGraph::start()
{
    for (int id : order)
    {
        Tech& t = techs[id];
        t.science    = 0;
        t.discovered = false;
    }

    frontier.clear();
    next.clear();

    auto it = techs.find(root);
    if (it == techs.end())
        return;                            // no root set: nothing is known, nothing to research

    it->second.discovered = true;
    frontier.insert(root);

    pruneFrontier();
    rebuildNext();
}

bool TechGraph::isDiscovered(int id) const
{
    auto it = techs.find(id);
    return it != techs.end() && it->second.discovered;
}

const std::unordered_set<int>& TechGraph::getFrontier() const
{
    return frontier;
}

const std::unordered_set<int>& TechGraph::getNext() const
{
    return next;
}

std::vector<int> TechGraph::getFrontierOrdered() const
{
    std::vector<int> out;
    for (int id : order)
        if (frontier.find(id) != frontier.end())
            out.push_back(id);
    return out;
}

Tech* TechGraph::getTech(int id)
{
    auto it = techs.find(id);
    return it == techs.end() ? nullptr : &it->second;
}

const Tech* TechGraph::getTech(int id) const
{
    auto it = techs.find(id);
    return it == techs.end() ? nullptr : &it->second;
}

std::vector<int> TechGraph::getTechIds() const
{
    return order;
}

int TechGraph::size() const
{
    return (int)order.size();
}

bool TechGraph::invest(int id, int amount)
{
    if (amount <= 0)
        return false;
    if (frontier.find(id) == frontier.end())
        return false;                      // only what the faction already knows can be researched

    techs[id].science += amount;
    return true;
}

// sigmoid( SUM(parent.science * w) - bias ). Undiscovered parents contribute nothing on their
// own -- their science is 0 -- so summing over EVERY parent is the same as summing over the
// discovered ones, and needs no extra bookkeeping.
float TechGraph::activation(int id) const
{
    if (techs.find(id) == techs.end())
        return 0.0f;

    return techSigmoid(netInput(id));
}

float TechGraph::netInput(int id) const
{
    auto it = techs.find(id);
    if (it == techs.end())
        return 0.0f;

    const Tech& t = it->second;

    // The gate: without an essential parent no amount of science makes it fire (sigmoid(-inf) is 0).
    if (!isOpen(id))
        return -std::numeric_limits<float>::infinity();

    float sum = 0.0f;
    for (const TechEdge& e : t.inputs)
    {
        auto p = techs.find(e.from);
        if (p != techs.end())
            sum += (float)p->second.science * e.weight;
    }

    return sum - t.bias;
}

// Every essential parent of the technology is known.
bool TechGraph::isOpen(int id) const
{
    for (const TechEdge& e : techs.at(id).inputs)
        if (e.essential && !isDiscovered(e.from))
            return false;
    return true;
}

// Only a child that is open counts: science for the others would wait for something else.
bool TechGraph::hasUndiscoveredChild(int id) const
{
    auto it = techs.find(id);
    if (it == techs.end())
        return false;

    for (int childId : it->second.outputs)
    {
        auto c = techs.find(childId);
        if (c != techs.end() && !c->second.discovered && isOpen(childId))
            return true;
    }
    return false;
}

// Next = every undiscovered technology fanning out of a Frontier node.
void TechGraph::rebuildNext()
{
    next.clear();
    for (int id : frontier)
    {
        const Tech& t = techs[id];
        for (int childId : t.outputs)
        {
            auto c = techs.find(childId);
            if (c != techs.end() && !c->second.discovered)
                next.insert(childId);
        }
    }
}

// A discovered technology with nothing undiscovered left to lead to cannot be researched any
// further, so it leaves the Frontier (it stays discovered). It comes back when what it leads to
// was only waiting for an essential parent, and that one is discovered.
void TechGraph::pruneFrontier()
{
    std::vector<int> spent;
    for (int id : frontier)
        if (!hasUndiscoveredChild(id))
            spent.push_back(id);

    for (int id : spent)
        frontier.erase(id);
}

std::vector<int> TechGraph::step()
{
    std::vector<int> discovered;

    // Candidates are recomputed first so a caller that only ever calls step() still sees a
    // correct Next set even if the graph was edited since the last turn.
    rebuildNext();

    // Winner takes all: the strongest candidate fires and drains its parents, so the others are
    // evaluated again with what is left.
    while (true)
    {
        bool fires = false;
        int winner = 0;
        float strongest = 0.0f;
        for (int id : order)               // A tie goes to the first one in the table.
        {
            if (next.count(id) == 0)
                continue;
            float a = netInput(id);
            if (techSigmoid(a) >= TECH_FIRING_THRESHOLD && (!fires || a > strongest))
            {
                fires = true;
                winner = id;
                strongest = a;
            }
        }
        if (!fires)
            break;

        for (const TechEdge& e : techs[winner].inputs)
            techs[e.from].science = 0;

        techs[winner].discovered = true;
        next.erase(winner);
        frontier.insert(winner);
        discovered.push_back(winner);
    }

    // Newly discovered nodes may have completed a parent's fan-out, and they open their own, or
    // one that was waiting for them as an essential parent.
    rebuildFrontier();

    return discovered;
}

// frontier = every discovered node that still has an undiscovered child (pruneFrontier drops
// the rest); next = their fan-out. Both are pure functions of the discovered flags, which is
// why a savegame only has to store those.
void TechGraph::rebuildFrontier()
{
    frontier.clear();
    for (int id : order)
        if (techs[id].discovered)
            frontier.insert(id);

    pruneFrontier();
    rebuildNext();
}

float TechGraph::getWeight(int fromId, int toId) const
{
    auto to = techs.find(toId);
    if (to == techs.end())
        return 0.0f;

    for (const TechEdge& e : to->second.inputs)
        if (e.from == fromId)
            return e.weight;

    return 0.0f;
}

bool TechGraph::setWeight(int fromId, int toId, float w)
{
    auto to = techs.find(toId);
    if (to == techs.end())
        return false;

    for (TechEdge& e : to->second.inputs)
        if (e.from == fromId)
        {
            e.weight = w;
            return true;
        }

    return false;
}

float TechGraph::getBias(int id) const
{
    auto it = techs.find(id);
    return it == techs.end() ? 0.0f : it->second.bias;
}

bool TechGraph::setBias(int id, float b)
{
    auto it = techs.find(id);
    if (it == techs.end())
        return false;

    it->second.bias = b;
    return true;
}

// ---------------------------------------------------------------------------------------

void TechTree::reset(int factionCount, const TechGraph& prototype)
{
    graphs.clear();
    targets.clear();
    pending.clear();
    if (factionCount < 0)
        factionCount = 0;

    graphs.reserve(factionCount);
    for (int i=0;i<factionCount;i++)
    {
        TechGraph g = prototype;      // same shape, same weights: the table is the same for all
        g.start();
        graphs.push_back(g);
    }
    targets.assign(factionCount, 0);
    pending.assign(factionCount, 0);
}

void TechTree::addFaction(const TechGraph& prototype)
{
    TechGraph g = prototype;
    g.start();
    graphs.push_back(g);
    targets.push_back(0);
    pending.push_back(0);
}

int TechTree::getPendingScience(int factionId) const
{
    if (factionId < 0 || factionId >= (int)pending.size())
        return 0;
    return pending[factionId];
}

int TechTree::getResearchTarget(int factionId) const
{
    if (factionId < 0 || factionId >= (int)targets.size())
        return 0;
    return targets[factionId];
}

bool TechTree::setResearchTarget(int factionId, int techId)
{
    if (factionId < 0 || factionId >= (int)graphs.size())
        return false;
    if (graphs[factionId].getFrontier().count(techId) == 0)
        return false;

    targets[factionId] = techId;
    return true;
}

bool TechTree::needsResearchTarget(int factionId) const
{
    if (factionId < 0 || factionId >= (int)graphs.size())
        return false;
    // Nothing left to research at all is not "needs a target" -- there is nothing to ask for.
    if (graphs[factionId].getFrontier().empty())
        return false;

    return graphs[factionId].getFrontier().count(targets[factionId]) == 0;
}

void TechTree::setPendingScience(int factionId, int science)
{
    if (factionId < 0 || factionId >= (int)pending.size())
        return;
    pending[factionId] = science < 0 ? 0 : science;
}

int TechTree::factionCount() const
{
    return (int)graphs.size();
}

TechGraph& TechTree::graph(int factionId)
{
    return graphs[factionId];
}

const TechGraph& TechTree::graph(int factionId) const
{
    return graphs[factionId];
}

std::vector<int> TechTree::advance(int factionId,
                                   const std::unordered_map<int,int>& investments,
                                   DependencyEvaluationEngine& dee)
{
    if (factionId < 0 || factionId >= (int)graphs.size())
        return std::vector<int>();

    TechGraph& g = graphs[factionId];

    for (const auto& kv : investments)
        g.invest(kv.first, kv.second);    // non-Frontier targets are rejected inside invest()

    std::vector<int> discovered = g.step();

    // The whole point of discovering something: open the buildables gated behind it.
    for (int id : discovered)
    {
        Tech* t = g.getTech(id);
        if (t != nullptr && t->depCode != TECH_NO_DEP_CODE)
            dee.regDep(factionContext(factionId), t->depCode);
    }

    return discovered;
}

bool TechTree::discover(int factionId, int techId, DependencyEvaluationEngine& dee)
{
    if (factionId < 0 || factionId >= (int)graphs.size())
        return false;

    TechGraph& g = graphs[factionId];
    Tech* t = g.getTech(techId);
    if (t == nullptr || t->discovered)
        return false;

    t->discovered = true;
    g.rebuildFrontier();                  // the Frontier and Next follow the discovered flags
    if (t->depCode != TECH_NO_DEP_CODE)
        dee.regDep(factionContext(factionId), t->depCode);
    return true;
}

std::vector<int> TechTree::advance(int factionId, int science, DependencyEvaluationEngine& dee)
{
    if (factionId < 0 || factionId >= (int)graphs.size())
        return std::vector<int>();

    // Bank first, spend second. The caller has already emptied its cities' SCIENCE counters, so
    // if there is no usable target yet -- the player has been prompted and has not answered --
    // the year's research would otherwise just vanish. It waits here instead and goes in whole
    // with the next investment.
    if (science > 0)
        pending[factionId] += science;

    std::unordered_map<int,int> investments;

    int target = getResearchTarget(factionId);
    if (target != 0 && pending[factionId] > 0 && graphs[factionId].getFrontier().count(target) > 0)
    {
        investments[target] = pending[factionId];
        pending[factionId] = 0;
    }

    // Still steps with an empty plan: a node can only fire off science already banked, but
    // stepping keeps the Frontier/Next bookkeeping current after e.g. a captured city.
    return advance(factionId, investments, dee);
}

// ---------------------------------------------------------------------------------------
// README.md's "Science" table. One row per technology, then one row per declared dependency.
// The node id IS the codes.h dependency code (see codes.h), so each technology registers its
// own code when it fires.

struct DefaultTechRow { int code; const char* name; };

static const DefaultTechRow DEFAULT_TECHS[] = {
    { TECH_LANGUAGE,                "Language"                },
    { TECH_HUNTING,                 "Hunting"                 },
    { TECH_AGRICULTURE,             "Agriculture"             },
    { TECH_FISHING,                 "Fishing"                 },
    { TECH_MINING,                  "Mining"                  },
    { TECH_MASONRY,                 "Masonry"                 },
    { TECH_THE_WHEEL,               "The Wheel"               },
    { TECH_ARCHERY,                 "Archery"                 },
    { TECH_WARRIOR_CODE,            "Warrior Code"            },
    { TECH_BRONZE_WORKING,          "Bronze Working"          },
    { TECH_ANIMAL_HUSBANDRY,        "Animal Husbandry"        },
    { TECH_POTTERY,                 "Pottery"                 },
    { TECH_ALPHABET,                "Alphabet"                },
    { TECH_CEREMONIAL_BURIAL,       "Ceremonial Burial"       },
    { TECH_WRITING,                 "Writing"                 },
    { TECH_MATHEMATICS,             "Mathematics"             },
    { TECH_IRON_WORKING,            "Iron Working"            },
    { TECH_HORSEBACK_RIDING,        "Horseback Riding"        },
    { TECH_CONSTRUCTION,            "Construction"            },
    { TECH_CURRENCY,                "Currency"                },
    { TECH_MYSTICISM,               "Mysticism"               },
    { TECH_MAP_MAKING,              "Map Making"              },
    { TECH_POLYTHEISM,              "Polytheism"              },
    { TECH_LITERATURE,              "Literature"              },
    { TECH_CODE_OF_LAWS,            "Code of Laws"            },
    { TECH_PHILOSOPHY,              "Philosophy"              },
    { TECH_METAL_CASTING,           "Metal Casting"           },
    { TECH_MONOTHEISM,              "Monotheism"              },
    { TECH_REPUBLIC,                "Republic"                },
    { TECH_MONARCHY,                "Monarchy"                },
    { TECH_FEUDALISM,               "Feudalism"               },
    { TECH_SHIP_BUILDING,           "Ship Building"           },
    { TECH_THEOLOGY,                "Theology"                },
    { TECH_EDUCATION,               "Education"               },
    { TECH_ASTRONOMY,               "Astronomy"               },
    { TECH_BANKING,                 "Banking"                 },
    { TECH_CHIVALRY,                "Chivalry"                },
    { TECH_PHYSICS,                 "Physics"                 },
    { TECH_GUNPOWDER,               "Gunpowder"               },
    { TECH_MAGNETISM,               "Magnetism"               },
    { TECH_CHEMISTRY,               "Chemistry"               },
    { TECH_METALLURGY,              "Metallurgy"              },
    { TECH_CHARTERS,                "Charters"                },
    { TECH_MUSIC,                   "Music"                   },
    { TECH_STEAM_POWER,             "Steam Power"             },
    { TECH_RAILROAD,                "Railroad"                },
    { TECH_INDUSTRIALIZATION,       "Industrialization"       },
    { TECH_MEDICINE,                "Medicine"                },
    { TECH_SCIENTIFIC_METHOD,       "Scientific Method"       },
    { TECH_MILITARY_TRADITION,      "Military Tradition"      },
    { TECH_CAPITALISM,              "Capitalism"              },
    { TECH_COMMUNISM,               "Communism"               },
    { TECH_FASCISM,                 "Fascism"                 },
    { TECH_STEEL,                   "Steel"                   },
    { TECH_COMBUSTION,              "Combustion"              },
    { TECH_ELECTRICITY,             "Electricity"             },
    { TECH_PLASTICS,                "Plastics"                },
    { TECH_AUTOMOBILES,             "Automobiles"             },
    { TECH_FLIGHT,                  "Flight"                  },
    { TECH_ATOMIC_THEORY,           "Atomic Theory"           },
    { TECH_SANITATION,              "Sanitation"              },
    { TECH_REFRIGERATION,           "Refrigeration"           },
    { TECH_LUFTWAFFE,               "Luftwaffe"               },
    { TECH_NUCLEAR_ENERGY,          "Nuclear Energy"          },
    { TECH_ELECTRONICS,             "Electronics"             },
    { TECH_ROCKETRY,                "Rocketry"                },
    { TECH_COMPUTERS,               "Computers"               },
    { TECH_ROBOTICS,                "Robotics"                },
    { TECH_ARTIFICIAL_INTELLIGENCE, "Artificial Intelligence" },
    { TECH_FUSION,                  "Fusion"                  }
};

// One row per (dependency -> technology) pair of README.md's table, carrying that table's
// weight factor: 1.0 is the default, everything else is relative to it. The stored edge weight
// is factor * TECH_DEFAULT_WEIGHT, so the whole set rescales from one constant.
// `essential` is the * of that table: the technology never comes without that dependency.
struct DefaultTechDep { int from; int to; float factor; bool essential = false; };

static const DefaultTechDep DEFAULT_DEPS[] = {
    { TECH_LANGUAGE, TECH_HUNTING, 1.0f },
    { TECH_HUNTING, TECH_AGRICULTURE, 1.0f },
    { TECH_HUNTING, TECH_FISHING, 1.0f },
    { TECH_LANGUAGE, TECH_MINING, 0.9f }, { TECH_HUNTING, TECH_MINING, 0.8f },
    { TECH_MINING, TECH_MASONRY, 1.0f },
    { TECH_AGRICULTURE, TECH_THE_WHEEL, 1.0f },
    { TECH_FISHING, TECH_ARCHERY, 0.8f }, { TECH_HUNTING, TECH_ARCHERY, 0.7f },
    { TECH_ARCHERY, TECH_WARRIOR_CODE, 0.8f }, { TECH_HUNTING, TECH_WARRIOR_CODE, 0.9f },
    { TECH_MINING, TECH_BRONZE_WORKING, 0.8f }, { TECH_HUNTING, TECH_BRONZE_WORKING, 0.8f },
    { TECH_AGRICULTURE, TECH_ANIMAL_HUSBANDRY, 0.8f }, { TECH_HUNTING, TECH_ANIMAL_HUSBANDRY, 0.9f },
    { TECH_MASONRY, TECH_POTTERY, 1.0f }, { TECH_AGRICULTURE, TECH_POTTERY, 1.0f },
    { TECH_LANGUAGE, TECH_ALPHABET, 1.0f },
    { TECH_WARRIOR_CODE, TECH_CEREMONIAL_BURIAL, 1.0f },
    { TECH_ALPHABET, TECH_WRITING, 1.0f },
    { TECH_MASONRY, TECH_MATHEMATICS, 0.7f }, { TECH_ALPHABET, TECH_MATHEMATICS, 0.9f },
    { TECH_MINING, TECH_IRON_WORKING, 0.3f }, { TECH_BRONZE_WORKING, TECH_IRON_WORKING, 1.0f },
    { TECH_WARRIOR_CODE, TECH_HORSEBACK_RIDING, 1.0f }, { TECH_ANIMAL_HUSBANDRY, TECH_HORSEBACK_RIDING, 1.0f, true },
    { TECH_ARCHERY, TECH_HORSEBACK_RIDING, 0.9f },
    { TECH_MASONRY, TECH_CONSTRUCTION, 1.0f, true }, { TECH_IRON_WORKING, TECH_CONSTRUCTION, 0.9f },
    { TECH_MATHEMATICS, TECH_CONSTRUCTION, 0.8f }, { TECH_THE_WHEEL, TECH_CONSTRUCTION, 0.9f },
    { TECH_IRON_WORKING, TECH_CURRENCY, 1.0f }, { TECH_MATHEMATICS, TECH_CURRENCY, 1.0f },
    { TECH_CEREMONIAL_BURIAL, TECH_MYSTICISM, 1.0f },
    { TECH_FISHING, TECH_MAP_MAKING, 1.0f }, { TECH_ALPHABET, TECH_MAP_MAKING, 1.0f },
    { TECH_POTTERY, TECH_MAP_MAKING, 1.0f },
    { TECH_WARRIOR_CODE, TECH_POLYTHEISM, 0.9f }, { TECH_MYSTICISM, TECH_POLYTHEISM, 1.0f },
    { TECH_WRITING, TECH_LITERATURE, 1.0f, true }, { TECH_ALPHABET, TECH_LITERATURE, 0.8f },
    { TECH_WRITING, TECH_CODE_OF_LAWS, 1.0f }, { TECH_WARRIOR_CODE, TECH_CODE_OF_LAWS, 1.0f },
    { TECH_MATHEMATICS, TECH_PHILOSOPHY, 0.9f }, { TECH_WRITING, TECH_PHILOSOPHY, 1.0f },
    { TECH_IRON_WORKING, TECH_METAL_CASTING, 0.9f }, { TECH_CONSTRUCTION, TECH_METAL_CASTING, 0.8f },
    { TECH_MYSTICISM, TECH_MONOTHEISM, 0.9f }, { TECH_POLYTHEISM, TECH_MONOTHEISM, 1.0f },
    { TECH_CODE_OF_LAWS, TECH_REPUBLIC, 1.0f }, { TECH_PHILOSOPHY, TECH_REPUBLIC, 1.0f },
    { TECH_POLYTHEISM, TECH_MONARCHY, 0.9f }, { TECH_MONOTHEISM, TECH_MONARCHY, 1.0f },
    { TECH_ARCHERY, TECH_FEUDALISM, 0.7f }, { TECH_MONARCHY, TECH_FEUDALISM, 1.0f },
    { TECH_CURRENCY, TECH_FEUDALISM, 0.9f },
    { TECH_CONSTRUCTION, TECH_SHIP_BUILDING, 1.0f }, { TECH_MAP_MAKING, TECH_SHIP_BUILDING, 1.0f },
    { TECH_METAL_CASTING, TECH_SHIP_BUILDING, 1.0f }, { TECH_FEUDALISM, TECH_SHIP_BUILDING, 1.0f },
    { TECH_MONOTHEISM, TECH_THEOLOGY, 1.0f }, { TECH_PHILOSOPHY, TECH_THEOLOGY, 1.0f },
    { TECH_ALPHABET, TECH_EDUCATION, 0.7f }, { TECH_LITERATURE, TECH_EDUCATION, 0.9f },
    { TECH_REPUBLIC, TECH_EDUCATION, 1.0f }, { TECH_THEOLOGY, TECH_EDUCATION, 1.0f },
    { TECH_ALPHABET, TECH_ASTRONOMY, 0.7f }, { TECH_MATHEMATICS, TECH_ASTRONOMY, 0.8f },
    { TECH_MAP_MAKING, TECH_ASTRONOMY, 0.8f }, { TECH_CEREMONIAL_BURIAL, TECH_ASTRONOMY, 0.8f },
    { TECH_SHIP_BUILDING, TECH_ASTRONOMY, 1.0f }, { TECH_EDUCATION, TECH_ASTRONOMY, 1.0f },
    { TECH_CURRENCY, TECH_BANKING, 0.9f, true }, { TECH_CODE_OF_LAWS, TECH_BANKING, 0.9f },
    { TECH_EDUCATION, TECH_BANKING, 1.0f },
    { TECH_MONOTHEISM, TECH_CHIVALRY, 0.9f }, { TECH_FEUDALISM, TECH_CHIVALRY, 1.0f },
    { TECH_MONARCHY, TECH_CHIVALRY, 1.0f }, { TECH_THEOLOGY, TECH_CHIVALRY, 0.9f },
    { TECH_ALPHABET, TECH_PHYSICS, 0.7f }, { TECH_MATHEMATICS, TECH_PHYSICS, 0.7f },
    { TECH_IRON_WORKING, TECH_PHYSICS, 0.8f }, { TECH_ASTRONOMY, TECH_PHYSICS, 1.0f },
    { TECH_POTTERY, TECH_GUNPOWDER, 0.6f }, { TECH_CEREMONIAL_BURIAL, TECH_GUNPOWDER, 0.5f },
    { TECH_FEUDALISM, TECH_GUNPOWDER, 1.0f },
    { TECH_MAP_MAKING, TECH_MAGNETISM, 0.6f }, { TECH_IRON_WORKING, TECH_MAGNETISM, 0.6f },
    { TECH_SHIP_BUILDING, TECH_MAGNETISM, 0.9f }, { TECH_ASTRONOMY, TECH_MAGNETISM, 1.0f },
    { TECH_CEREMONIAL_BURIAL, TECH_CHEMISTRY, 0.4f }, { TECH_POTTERY, TECH_CHEMISTRY, 0.4f },
    { TECH_GUNPOWDER, TECH_CHEMISTRY, 0.9f }, { TECH_PHYSICS, TECH_CHEMISTRY, 1.0f },
    { TECH_IRON_WORKING, TECH_METALLURGY, 0.5f }, { TECH_BRONZE_WORKING, TECH_METALLURGY, 0.5f },
    { TECH_METAL_CASTING, TECH_METALLURGY, 0.8f }, { TECH_CHEMISTRY, TECH_METALLURGY, 1.0f },
    { TECH_CURRENCY, TECH_CHARTERS, 0.5f }, { TECH_BANKING, TECH_CHARTERS, 0.7f },
    { TECH_WRITING, TECH_CHARTERS, 0.4f }, { TECH_CODE_OF_LAWS, TECH_CHARTERS, 0.4f },
    { TECH_PHILOSOPHY, TECH_CHARTERS, 1.0f },
    { TECH_CEREMONIAL_BURIAL, TECH_MUSIC, 0.4f }, { TECH_MATHEMATICS, TECH_MUSIC, 0.2f },
    { TECH_LITERATURE, TECH_MUSIC, 0.3f }, { TECH_MYSTICISM, TECH_MUSIC, 0.5f },
    { TECH_EDUCATION, TECH_MUSIC, 1.0f },
    { TECH_EDUCATION, TECH_STEAM_POWER, 0.1f }, { TECH_CHEMISTRY, TECH_STEAM_POWER, 0.2f },
    { TECH_PHYSICS, TECH_STEAM_POWER, 0.4f }, { TECH_METAL_CASTING, TECH_STEAM_POWER, 0.3f },
    { TECH_STEAM_POWER, TECH_RAILROAD, 0.6f, true }, { TECH_METALLURGY, TECH_RAILROAD, 0.4f },
    { TECH_STEAM_POWER, TECH_INDUSTRIALIZATION, 0.9f }, { TECH_CHARTERS, TECH_INDUSTRIALIZATION, 1.0f },
    { TECH_MAGNETISM, TECH_INDUSTRIALIZATION, 0.9f }, { TECH_CODE_OF_LAWS, TECH_INDUSTRIALIZATION, 0.8f },
    { TECH_CURRENCY, TECH_INDUSTRIALIZATION, 0.5f }, { TECH_METALLURGY, TECH_INDUSTRIALIZATION, 0.7f },
    { TECH_CHEMISTRY, TECH_MEDICINE, 0.2f }, { TECH_EDUCATION, TECH_MEDICINE, 0.2f },
    { TECH_PHILOSOPHY, TECH_MEDICINE, 0.1f }, { TECH_PHYSICS, TECH_MEDICINE, 0.1f },
    { TECH_MEDICINE, TECH_SCIENTIFIC_METHOD, 0.3f }, { TECH_PHYSICS, TECH_SCIENTIFIC_METHOD, 0.3f },
    { TECH_MAGNETISM, TECH_SCIENTIFIC_METHOD, 0.2f },
    { TECH_WARRIOR_CODE, TECH_MILITARY_TRADITION, 0.3f }, { TECH_HORSEBACK_RIDING, TECH_MILITARY_TRADITION, 0.3f },
    { TECH_LITERATURE, TECH_MILITARY_TRADITION, 0.5f }, { TECH_CHIVALRY, TECH_MILITARY_TRADITION, 0.6f },
    { TECH_EDUCATION, TECH_MILITARY_TRADITION, 0.7f }, { TECH_GUNPOWDER, TECH_MILITARY_TRADITION, 0.8f },
    { TECH_CHEMISTRY, TECH_MILITARY_TRADITION, 0.9f },
    { TECH_INDUSTRIALIZATION, TECH_CAPITALISM, 0.2f }, { TECH_CHARTERS, TECH_CAPITALISM, 0.5f },
    { TECH_SHIP_BUILDING, TECH_CAPITALISM, 0.2f },
    { TECH_INDUSTRIALIZATION, TECH_COMMUNISM, 0.4f }, { TECH_CHARTERS, TECH_COMMUNISM, 0.2f },
    { TECH_PHILOSOPHY, TECH_COMMUNISM, 0.3f },
    { TECH_COMMUNISM, TECH_FASCISM, 0.4f }, { TECH_CAPITALISM, TECH_FASCISM, 0.4f },
    { TECH_INDUSTRIALIZATION, TECH_FASCISM, 0.1f },
    { TECH_INDUSTRIALIZATION, TECH_STEEL, 0.2f }, { TECH_METALLURGY, TECH_STEEL, 0.4f, true },
    { TECH_CHEMISTRY, TECH_STEEL, 0.2f },
    { TECH_CHEMISTRY, TECH_COMBUSTION, 0.5f }, { TECH_CAPITALISM, TECH_COMBUSTION, 0.4f },
    { TECH_PHYSICS, TECH_COMBUSTION, 0.3f },
    { TECH_STEAM_POWER, TECH_ELECTRICITY, 0.2f }, { TECH_COMBUSTION, TECH_ELECTRICITY, 0.2f },
    { TECH_MAGNETISM, TECH_ELECTRICITY, 0.2f }, { TECH_PHYSICS, TECH_ELECTRICITY, 0.2f },
    { TECH_SCIENTIFIC_METHOD, TECH_PLASTICS, 0.2f }, { TECH_CHEMISTRY, TECH_PLASTICS, 0.3f },
    { TECH_COMBUSTION, TECH_PLASTICS, 0.4f }, { TECH_CAPITALISM, TECH_PLASTICS, 0.1f },
    { TECH_STEEL, TECH_AUTOMOBILES, 0.3f }, { TECH_COMBUSTION, TECH_AUTOMOBILES, 0.6f, true },
    { TECH_INDUSTRIALIZATION, TECH_AUTOMOBILES, 0.3f },
    { TECH_COMBUSTION, TECH_FLIGHT, 0.2f }, { TECH_STEEL, TECH_FLIGHT, 0.2f },
    { TECH_ASTRONOMY, TECH_FLIGHT, 0.2f },
    { TECH_SCIENTIFIC_METHOD, TECH_ATOMIC_THEORY, 0.2f }, { TECH_PHYSICS, TECH_ATOMIC_THEORY, 0.5f },
    { TECH_MAGNETISM, TECH_ATOMIC_THEORY, 0.5f }, { TECH_ELECTRICITY, TECH_ATOMIC_THEORY, 0.2f },
    { TECH_EDUCATION, TECH_ATOMIC_THEORY, 0.2f },
    { TECH_SCIENTIFIC_METHOD, TECH_SANITATION, 0.2f }, { TECH_MEDICINE, TECH_SANITATION, 0.9f },
    { TECH_CAPITALISM, TECH_SANITATION, 0.2f },
    { TECH_MEDICINE, TECH_REFRIGERATION, 0.3f }, { TECH_CHEMISTRY, TECH_REFRIGERATION, 0.2f },
    { TECH_ELECTRICITY, TECH_REFRIGERATION, 0.4f },
    { TECH_FLIGHT, TECH_LUFTWAFFE, 0.7f, true }, { TECH_MILITARY_TRADITION, TECH_LUFTWAFFE, 0.2f },
    { TECH_FASCISM, TECH_LUFTWAFFE, 0.2f },
    { TECH_ATOMIC_THEORY, TECH_NUCLEAR_ENERGY, 0.6f, true }, { TECH_MAGNETISM, TECH_NUCLEAR_ENERGY, 0.7f },
    { TECH_EDUCATION, TECH_NUCLEAR_ENERGY, 0.2f },
    { TECH_ATOMIC_THEORY, TECH_ELECTRONICS, 0.3f }, { TECH_MAGNETISM, TECH_ELECTRONICS, 0.3f },
    { TECH_ELECTRICITY, TECH_ELECTRONICS, 0.4f, true },
    { TECH_FLIGHT, TECH_ROCKETRY, 0.8f }, { TECH_ASTRONOMY, TECH_ROCKETRY, 0.3f },
    { TECH_ELECTRONICS, TECH_ROCKETRY, 0.2f },
    { TECH_ELECTRONICS, TECH_COMPUTERS, 0.8f }, { TECH_EDUCATION, TECH_COMPUTERS, 0.2f },
    { TECH_MATHEMATICS, TECH_COMPUTERS, 0.2f, true },
    { TECH_ELECTRONICS, TECH_ROBOTICS, 0.3f }, { TECH_COMPUTERS, TECH_ROBOTICS, 0.7f },
    { TECH_INDUSTRIALIZATION, TECH_ROBOTICS, 0.2f },
    { TECH_ELECTRONICS, TECH_ARTIFICIAL_INTELLIGENCE, 0.6f }, { TECH_COMPUTERS, TECH_ARTIFICIAL_INTELLIGENCE, 0.7f, true },
    { TECH_MATHEMATICS, TECH_ARTIFICIAL_INTELLIGENCE, 0.3f },
    { TECH_COMPUTERS, TECH_FUSION, 0.4f }, { TECH_NUCLEAR_ENERGY, TECH_FUSION, 0.9f, true },
    { TECH_ATOMIC_THEORY, TECH_FUSION, 0.3f }
};

TechGraph buildDefaultTechGraph()
{
    TechGraph g;

    for (unsigned int i=0;i<sizeof(DEFAULT_TECHS)/sizeof(DEFAULT_TECHS[0]);i++)
        g.addTech(DEFAULT_TECHS[i].code, DEFAULT_TECHS[i].name, DEFAULT_TECHS[i].code);

    g.setRoot(TECH_ROOT);

    for (unsigned int i=0;i<sizeof(DEFAULT_DEPS)/sizeof(DEFAULT_DEPS[0]);i++)
        g.addEdge(DEFAULT_DEPS[i].from, DEFAULT_DEPS[i].to, DEFAULT_DEPS[i].factor, DEFAULT_DEPS[i].essential);

    // Both passes need the whole graph: a node's share of its dependencies is only known once
    // all of them are wired, and so is its depth.
    g.normalizeWeights();
    g.computeBiases();

    return g;
}

void initTechnologies(TechTree& tree, int factionCount, DependencyEvaluationEngine& dee)
{
    tree.reset(factionCount, buildDefaultTechGraph());

    // Every faction starts knowing the root (TechGraph::start() marks it discovered); the
    // DEE has to be told too, or a buildable gated on Language would never appear.
    for (int f=0;f<factionCount;f++)
    {
        const Tech* rootTech = tree.graph(f).getTech(TECH_ROOT);
        if (rootTech != nullptr && rootTech->depCode != TECH_NO_DEP_CODE)
            dee.regDep(factionContext(f), rootTech->depCode);
    }
}

void addFactionTechnologies(TechTree& tree, int factionId, DependencyEvaluationEngine& dee)
{
    if (factionId != tree.factionCount())
    {
        printf("addFactionTechnologies: faction %d is not the next one (%d).\n", factionId, tree.factionCount());
        return;
    }
    tree.addFaction(buildDefaultTechGraph());

    const Tech* rootTech = tree.graph(factionId).getTech(TECH_ROOT);
    if (rootTech != nullptr && rootTech->depCode != TECH_NO_DEP_CODE)
        dee.regDep(factionContext(factionId), rootTech->depCode);
}
