/* usercontrols.cpp -- keyboard and mouse (bunmei's usercontrols.cpp).
 *
 * @NOTE: Same structure as bunmei: keys and clicks only set controller registers or push
 *   CommandOrders (coordinator.h); update() and processCommandOrders() (engine.cpp) act on them.
 *   GLFW calls these from bunmei2.cpp's callbacks with GLUT-like arguments.
 *   What is not ported yet is listed as @TODO in the place bunmei handles it.
 */
#include <assert.h>
#include <stdio.h>
#include <string>
#include <iostream>
#include <sstream>
#include <unordered_map>

#include "glheaders.h"
#include "mapmodel.h"
#include "units/Unit.h"
#include "engine.h"
#include "Faction.h"
#include "diplomacy.h"
#include "coordinator.h"
#include "usercontrols.h"
#include "mapcamera.h"
#include "messages.h"
#include "City.h"
#include "cityscreenui.h"
#include "commerceui.h"
#include "tileinfoui.h"
#include "marketui.h"
#include "savegame.h"
#include "mapio.h"
#include "dee.h"
#include "government.h"
#include "religion.h"


extern Coordinator coordinator;
extern Factions factions;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern Map map;

extern bool autoEndOfTurn;
extern bool deferWelcome;

extern Controller controller;
extern DependencyEvaluationEngine dee;
extern DiplomacyTable diplomacy;

// Mouse offset for camera zoom in and out.
int _xoffset = 0;
int _yoffset = 0;

bool goToMode = false;

extern int year;

void handleKeypress(unsigned char key, int x, int y) {

    if (controller.isTeletype())
    {
        if (key == 13) // Enter key
        {

            // bunmei's six commands, verbatim.
            if (controller.str.find("/help")!=std::string::npos)
            {
                message(year, coordinator.a_f_id, "Available commands: /savemap, /save, /newciv, /fundamental, /citytax");
            } else
            if (controller.str.find("/nofog")!=std::string::npos)
            {
                noFogForAll();
            } else
            if (controller.str.find("/discover")!=std::string::npos)
            {
                // /discover <tech code> -- the calling faction discovers that technology at once.
                // The code is the README Science code, hex (0x2d) or decimal. Goes through a CommandOrder.
                std::istringstream iss(controller.str);
                std::string cmd, code;
                iss >> cmd >> code;

                char *end = nullptr;
                long techid = code.empty() ? 0 : strtol(code.c_str(), &end, 0);
                if (code.empty() || *end != '\0' || techid <= 0)
                {
                    message(year, coordinator.a_f_id, "Usage: /discover <tech code>, e.g. /discover 0x2d");
                }
                else
                {
                    CommandOrder co;
                    co.command = Command::DiscoverTechOrder;
                    co.parameters.factionid = coordinator.a_f_id;
                    co.parameters.techid = (int)techid;
                    coordinator.push(co);
                }
            } else
            if (controller.str.find("/ruthless")!=std::string::npos)
            {
                // /ruthless -- toggles: a unit taking an enemy city destroys it instead of conquering it.
                ruthless = !ruthless;
                message(year, coordinator.a_f_id, "Ruthless mode is %s: captured cities are %s.", ruthless ? "ON" : "OFF", ruthless ? "destroyed" : "conquered");
            } else
            if (controller.str.find("/savemap")!=std::string::npos)
            {
                // /savemap mapnamefile  ->  saves/mapnamefile.map
                std::istringstream iss(controller.str);
                std::string cmd, mapname;
                iss >> cmd >> mapname;

                if (!mapname.empty())
                {
                    std::string path = "saves/" + mapname + ".map";
                    saveMap(path);
                    message(year, coordinator.a_f_id, "Map saved to %s.", path.c_str());
                }
                else
                {
                    message(year, coordinator.a_f_id, "Usage: /savemap <mapnamefile>");
                }
            } else
            if (controller.str.find("/save")!=std::string::npos)
            {
                // /save [filename]  ->  saves/[filename] (default "savegame.dat"); savegame()
                // itself routes into saves/ and writes the paired map alongside it.
                std::istringstream iss(controller.str);
                std::string cmd, savegamefilename;
                iss >> cmd >> savegamefilename;

                if (savegamefilename.empty())
                    savegamefilename = "savegame.dat";

                savegame(savegamefilename.c_str());
            } else
            if (controller.str.find("/newciv")!=std::string::npos)
            {
                // /newciv -- a new civilization arises somewhere on free land (handy for
                // debugging). Goes through a CommandOrder like every other action.
                CommandOrder co;
                co.command = Command::NewFactionOrder;
                co.parameters.factionid = coordinator.a_f_id;
                coordinator.push(co);
            } else
            if (controller.str.find("/fundamental")!=std::string::npos)
            {
                // /fundamental r1,r2,r3,r4  -> the share of each city's TRADE that endOfYear()
                // turns into COINS, SCIENCE, CULTURE and LUXURY for the CALLING faction
                // (coordinator.a_f_id). Goes through a CommandOrder like every other action.
                std::istringstream iss(controller.str);
                std::string cmd, list;
                iss >> cmd >> list;

                float parsed[FUNDAMENTAL_RATES];
                int n = sscanf(list.c_str(), "%f,%f,%f,%f", &parsed[0], &parsed[1], &parsed[2], &parsed[3]);

                if (n == 4)
                {
                    CommandOrder co;
                    co.command = Command::SetFundamentalRatesOrder;
                    co.parameters.factionid = coordinator.a_f_id;
                    for (int i=0;i<4;i++)
                        co.parameters.rates[i] = parsed[i];
                    coordinator.push(co);
                }
                else
                {
                    message(year, coordinator.a_f_id, "Usage: /fundamental <coins>,<science>,<culture>,<luxury>");
                }
            } else
            if (controller.str.find("/citytax")!=std::string::npos)
            {
                // /citytax <value>  -> the share (0 to 1) of the coins gathered by each city of the
                // CALLING faction that goes to its capital every year. Goes through a CommandOrder.
                std::istringstream iss(controller.str);
                std::string cmd, rest;
                float tax;

                if ((iss >> cmd >> tax) && !(iss >> rest) && tax >= 0.0f && tax <= 1.0f)
                {
                    CommandOrder co;
                    co.command = Command::SetCityTaxOrder;
                    co.parameters.factionid = coordinator.a_f_id;
                    co.parameters.rates[0] = tax;
                    coordinator.push(co);
                }
                else
                {
                    message(year, coordinator.a_f_id, "Usage: /citytax <value from 0 to 1>, e.g. /citytax 0.3");
                }
            } else
            if (controller.str.find("/autoplayer")!=std::string::npos)
            {
                // /autoplayer on|off -- hands the calling faction to the AI, or takes it back.
                // Goes through a CommandOrder like every other action; the handler checks the
                // faction exists again, because this side is only the local caller.
                //
                // "off" is tested first: "/autoplayer off" contains "on" as a substring of
                // "off" is false, but find("on") would also match a filename or a stray word
                // later on the line -- order plus an explicit token read keeps it honest.
                std::istringstream iss(controller.str);
                std::string cmd, token;
                iss >> cmd >> token;

                if ((token == "on" || token == "off") &&
                    factions.has(coordinator.a_f_id))
                {
                    CommandOrder co;
                    co.command = Command::SetAutoPlayerOrder;
                    co.parameters.factionid = coordinator.a_f_id;
                    co.parameters.enabled   = (token == "on");
                    coordinator.push(co);
                }
                else
                {
                    message(year, coordinator.a_f_id, "Usage: /autoplayer on|off");
                }
            } else
            if (controller.str.find("/enable")!=std::string::npos)
            {
                // /enable world 0x01
                // /enable faction 0x03      (faction is the active/controlling one, coordinator.a_f_id)
                // /enable city Kattegate 0x01
                //
                // Parsed and validated here, then pushed: the command carries a DEP_SCOPE_*
                // and the ids, never a pre-encoded dee context. The handler checks the scope,
                // the code and the faction/city again -- this side only knows what the local
                // player typed.
                std::istringstream iss(controller.str);
                std::string cmd, scope, token;
                iss >> cmd >> scope;

                CommandOrder co;
                co.command = Command::RegisterDependencyOrder;
                co.parameters.factionid = coordinator.a_f_id;
                co.parameters.cityid    = 0;
                co.parameters.codeid    = 0;
                co.parameters.scope     = -1;

                std::string cityname;
                if (scope == "city")
                    iss >> cityname;
                iss >> token;

                // A malformed code must not push anything: stol throws on garbage, and an
                // unparsed token would otherwise register code 0 somewhere.
                bool parsed = false;
                if (!token.empty())
                {
                    try
                    {
                        co.parameters.codeid = (int)std::stol(token, nullptr, 16);
                        parsed = co.parameters.codeid != 0;
                    }
                    catch (const std::exception&) { parsed = false; }
                }

                if (!parsed)
                {
                    message(year, coordinator.a_f_id, "Usage: /enable world|faction|city [<cityname>] <hexcode>");
                }
                else if (scope == "world")
                {
                    co.parameters.scope = DEP_SCOPE_WORLD;
                    coordinator.push(co);
                }
                else if (scope == "faction")
                {
                    co.parameters.scope = DEP_SCOPE_FACTION;
                    coordinator.push(co);
                }
                else if (scope == "city")
                {
                    // Resolve the NAME to an id here -- the command addresses a city by id,
                    // like every other city order, so the name never leaves this function.
                    City* target = nullptr;
                    for (auto& [k,c] : cities)
                    {
                        if (cityname == c->name)
                        {
                            target = c;
                            break;
                        }
                    }

                    if (target != nullptr)
                    {
                        co.parameters.scope  = DEP_SCOPE_CITY;
                        co.parameters.cityid = target->id;
                        coordinator.push(co);
                    }
                    else
                    {
                        message(year, coordinator.a_f_id, "City '%s' not found.", cityname.c_str());
                    }
                }
                else
                {
                    message(year, coordinator.a_f_id, "Usage: /enable world|faction|city [<cityname>] <hexcode>");
                }
            }

            controller.teletype = false;
            message(year, coordinator.a_f_id, controller.str.c_str());

            controller.str.clear();
        }
        else if (key == 127) // Backspace key
        {
            if (!controller.str.empty())
            {
                controller.str.pop_back();
                fflush(stdout);
            }
        }
        else
        {
            controller.str += key;
        }
    } else

    switch (key) {
        case 27: //Escape key
        {
            if (controller.view == 2 || controller.view == 3 || controller.view == 4 || controller.view == 7)
            {
                controller.view = 1;
            }
            else if (controller.view == 8)      // the market's resource screen goes back to the market
            {
                controller.view = 7;
            }
        }
        break;
        case 'Q':
            {
                controller.interrupt();
            }
        break;
        case 'p':autoEndOfTurn = !autoEndOfTurn;break;
        case '&':controller.view = (controller.view == 7) ? 1 : 7;break;   // market screen (marketui.cpp)
        case '!':
        {
            controller.view = 1;
            // Leaving the intro: now the factions are welcomed and the human hears its song.
            if (deferWelcome)
            {
                deferWelcome = false;
                for (auto& f: factions)
                    welcomeFaction(f);
            }
        }
        break;
        case '#':controller.view = (controller.view == 3) ? 1 : 3;break;
        case 'a':controller.registers.roll-=1.0f;break;
        case 'd':controller.registers.roll+=1.0f;break;
        case 'w':controller.registers.pitch-=1.0;break;
        case 's':controller.registers.pitch+=1.0;break;
        case 'q':controller.registers.pitch-=1.0;controller.registers.roll-=1.0f;break;
        case 'e':controller.registers.pitch-=1.0;controller.registers.roll+=1.0f;break;
        case 'z':controller.registers.pitch+=1.0;controller.registers.roll-=1.0f;break;
        case 'c':controller.registers.pitch+=1.0;controller.registers.roll+=1.0f;break;
        case 'f':controller.registers.yaw+=1.0;break;
        case 'g':controller.registers.yaw-=1.0;break;
        // @TODO: 'y'/'h' (registers.precesion -> Faction::vmapoffset): the renderer cannot draw a
        //   latitude offset yet (bunmei2.cpp asserts it stays 0).
        case 'k':
        {

            int targetFactionId = -1;
            int activeFactionId = coordinator.a_f_id;

            targetFactionId = findNearbyEnemyFactionId(coordinator.a_u_id, 5);

            if (targetFactionId == -1)
            {
                printf("No nearby unit found within 5 tiles.\n");
                break;
            }

            // Guardrail before anything is offered: the same three things the handler will
            // re-check. Cheaper to refuse here than to raise a dialog whose answer gets
            // thrown away on the other side.
            if (!factions.has(activeFactionId) ||
                !factions.has(targetFactionId) ||
                activeFactionId == targetFactionId)
            {
                printf("Cannot negotiate with faction %d.\n", targetFactionId);
                break;
            }

            // They are waiting for an answer: give it.
            if (diplomacy[activeFactionId][targetFactionId].hasOfferFrom(targetFactionId, year))
            {
                askTreaty(targetFactionId, activeFactionId);
                break;
            }

            // Faction::song defaults to nullptr and only initFactions() fills it in, so this
            // has to be guarded: a faction without a song (a test world) crashed the key outright.
            if (factions[targetFactionId]->song) factions[targetFactionId]->song();

            int current = diplomacy[activeFactionId][targetFactionId].status;
            std::vector<int> choices;
            std::vector<std::string> options;
            for (int status = VASSALAGE; status >= CEASEFIRE; status--)
            {
                choices.push_back(status);
                options.push_back(std::string(statusName(status)) + (status == current ? " (current)" : ""));
            }
            if (current != FOE)
            {
                choices.push_back(FOE);
                options.push_back("Declare WAR.");
            }
            options.push_back("Nothing.");

            controller.query.active  = true;
            controller.query.message = std::string("What shall we offer to ") + factions[targetFactionId]->name + "?";
            controller.query.options = options;
            // The answer only PUSHES: the relation is shared state, so processCommandOrders()
            // changes it, and checks everything again.
            controller.query.selected = [targetFactionId, activeFactionId, choices](int i)
            {
                if (i >= (int)choices.size())
                    return;                     // Nothing.

                CommandOrder co;
                co.command = (choices[i] == FOE) ? Command::SetDiplomacyOrder : Command::OfferTreatyOrder;
                co.parameters.factionid       = activeFactionId;
                co.parameters.targetfactionid = targetFactionId;
                co.parameters.status          = choices[i];
                coordinator.push(co);
            };
        }
        break;
        case 'V':   // goVernment
        {
            int factionId = coordinator.a_f_id;

            // Only a human chooses here, and only one dialog fits on the screen.
            if (!factions.has(factionId) || factions[factionId]->autoPlayer || controller.query.active)
                break;

            std::vector<int> choices = availableGovernments(factionId, dee);
            std::vector<std::string> options;
            for (int type : choices)
            {
                std::string option = getGovernment(type)->name;
                if (type == factions[factionId]->gvt)
                    option += " (current)";
                options.push_back(option);
            }

            controller.query.active  = true;
            controller.query.message = std::string("How shall the ") + factions[factionId]->name + " be governed?";
            controller.query.options = options;
            // The answer only pushes the order; picking the current government changes nothing.
            controller.query.selected = [factionId, choices](int i)
            {
                CommandOrder co;
                co.command = Command::SetGovernmentOrder;
                co.parameters.factionid    = factionId;
                co.parameters.governmentid = choices[i];
                coordinator.push(co);
            };
        }
        break;
        case 'W':   // Worship: the state religion
        {
            int factionId = coordinator.a_f_id;

            // Only a human chooses here, and only one dialog fits on the screen.
            if (!factions.has(factionId) || factions[factionId]->autoPlayer || controller.query.active)
                break;

            std::vector<int> choices = availableReligions(dee);
            std::vector<std::string> options;
            for (int type : choices)
            {
                std::string option = (type == RELIGION_NONE) ? "None" : getReligion(type)->name;
                if (type == factions[factionId]->religion)
                    option += " (current)";
                options.push_back(option);
            }

            controller.query.active  = true;
            controller.query.message = std::string("What shall be the state religion of the ") + factions[factionId]->name + "?";
            controller.query.options = options;
            // The answer only pushes the order; picking the current religion changes nothing.
            controller.query.selected = [factionId, choices](int i)
            {
                CommandOrder co;
                co.command = Command::SetStateReligionOrder;
                co.parameters.factionid  = factionId;
                co.parameters.religionid = choices[i];
                coordinator.push(co);
            };
        }
        break;
        case ' ':
        {
            CommandOrder co;
            co.command = Command::EndTurnOrder;
            co.parameters.factionid = coordinator.a_f_id;
            coordinator.push(co);
        }
        break;
        case 't':controller.teletype=true;break;
        case 'l':controller.showLandOwnership = !controller.showLandOwnership;break;
        case 'G':
        {
             if (units.find(coordinator.a_u_id) != units.end())
            {
                goToMode = true;
            }           
        }
        break;
        case 'C':
        {
            if (units.find(coordinator.a_u_id) != units.end())
            {
                MapScreenCoordinate c = map.worldToMap(coordinate(units[coordinator.a_u_id]->latitude,units[coordinator.a_u_id]->longitude));
                centermapinmap(c.lat, c.lon);
                resetzoom();
            }
        }
        break;
        case 9:
        {
            coordinator.a_u_id = nextMovableUnitId(coordinator.a_f_id);
            ensureActiveUnitInView();
            printf("Controlling %d\n",coordinator.a_u_id);
        }
        break;
        case 'b':
        {
            if (units.find(coordinator.a_u_id) != units.end())
            {
                if (units[coordinator.a_u_id]->canBuildCity())
                {
                    CommandOrder co;
                    co.command = Command::BuildCityOrder;
                    co.parameters.spawnid = coordinator.a_u_id;
                    co.parameters.factionid = coordinator.a_f_id;
                    coordinator.push(co);
                }
            }
        }
        break;
        case 'B':   // Board a ship docked in this city
        {
            CommandOrder co;
            co.command = Command::BoardShipOrder;
            co.parameters.spawnid = coordinator.a_u_id;
            co.parameters.factionid = coordinator.a_f_id;
            coordinator.push(co);
        }
        break;
        case 'J':
        {
            CommandOrder co;
            co.command = Command::JoinCityOrder;
            co.parameters.spawnid = coordinator.a_u_id;
            co.parameters.factionid = coordinator.a_f_id;
            coordinator.push(co);
        }
        break;
        case 'D':
        {
            CommandOrder co;
            co.command = Command::DisbandUnitOrder;
            co.parameters.spawnid = coordinator.a_u_id;
            co.parameters.factionid = coordinator.a_f_id;
            coordinator.push(co);
        }
        break;
        case 'r':
        {
            CommandOrder co;
            co.command = Command::BuildRoadOrder;
            co.parameters.spawnid = coordinator.a_u_id;
            co.parameters.factionid = coordinator.a_f_id;
            coordinator.push(co);
        }
        break;
        case 'R':
        {
            CommandOrder co;
            co.command = Command::BuildRailroadOrder;
            co.parameters.spawnid = coordinator.a_u_id;
            co.parameters.factionid = coordinator.a_f_id;
            coordinator.push(co);
        }
        break;
        case 'I':
        {
            CommandOrder co;
            co.command = Command::BuildIrrigationOrder;
            co.parameters.spawnid = coordinator.a_u_id;
            co.parameters.factionid = coordinator.a_f_id;
            coordinator.push(co);
        }
        break;
        case 'M':
        {
            CommandOrder co;
            co.command = Command::BuildMineOrder;
            co.parameters.spawnid = coordinator.a_u_id;
            co.parameters.factionid = coordinator.a_f_id;
            coordinator.push(co);
        }
        break;
        case 'U':
        {
            CommandOrder co;
            co.command = Command::BuildQuarryOrder;
            co.parameters.spawnid = coordinator.a_u_id;
            co.parameters.factionid = coordinator.a_f_id;
            coordinator.push(co);
        }
        break;
        case 'A':
        {
            CommandOrder co;
            co.command = Command::BuildCampOrder;
            co.parameters.spawnid = coordinator.a_u_id;
            co.parameters.factionid = coordinator.a_f_id;
            coordinator.push(co);
        }
        break;
        case 'E':
        {
            CommandOrder co;
            co.command = Command::BuildDerrickOrder;
            co.parameters.spawnid = coordinator.a_u_id;
            co.parameters.factionid = coordinator.a_f_id;
            coordinator.push(co);
        }
        break;
        case 'P':
        {
            CommandOrder co;
            co.command = Command::BuildPlantationOrder;
            co.parameters.spawnid = coordinator.a_u_id;
            co.parameters.factionid = coordinator.a_f_id;
            coordinator.push(co);
        }
        break;
        case 'L':   // cLean: Swamp/Jungle -> Grassland, Forest -> Plains
        {
            CommandOrder co;
            co.command = Command::BuildCleanOrder;
            co.parameters.spawnid = coordinator.a_u_id;
            co.parameters.factionid = coordinator.a_f_id;
            coordinator.push(co);
        }
        break;
        case 'F':
        {
            CommandOrder co;
            co.command = Command::FortifyUnitOrder;
            co.parameters.spawnid = coordinator.a_u_id;
            co.parameters.factionid = coordinator.a_f_id;
            coordinator.push(co);
        }
        break;
        case 'S':
        {
            CommandOrder co;
            co.command = Command::SentryUnitOrder;
            co.parameters.spawnid = coordinator.a_u_id;
            co.parameters.factionid = coordinator.a_f_id;
            coordinator.push(co);
        }
        default:break;
    }
}


void processMouse(int button, int state, int mods, int x, int y)
{
    if ((state == GLFW_PRESS))
    {
        _xoffset = _yoffset = 0;

        // The dialog is a modal overlay on top of whatever view is active: it must consume
        // the click itself, before any view-specific handling below (city screen, unit/city
        // selection, ...) sees it.
        if (button == GLFW_MOUSE_BUTTON_LEFT && controller.query.active)
        {
            clickOnDialog(controller.query, x, y);
            return;
        }

        switch (controller.view)
        {
            case 1:
            {
                // Ctrl+click: the tile info box (tileinfoui.cpp), a debugging aid. Nothing else happens.
                if (button == GLFW_MOUSE_BUTTON_LEFT && (mods & GLFW_MOD_CONTROL))
                {
                    openTileInfo(getTileAt(x,y));
                    break;
                }
                // @NOTE: On linux the right button on the touchpad sometimes do not work.
                if (GLFW_MOUSE_BUTTON_RIGHT == button || GLFW_MOUSE_BUTTON_MIDDLE == button)
                {
                    zoommapout();
                }
                if (button == GLFW_MOUSE_BUTTON_LEFT)
                {
                    centermap(x,y);
                    if (goToMode)
                    {
                        // Command pattern: sending a unit somewhere is a game action, so it
                        // goes through the queue. goToMode itself is view state (this client
                        // is waiting for a destination click) and stays here.
                        auto goToUnit = units.find(coordinator.a_u_id);
                        if (goToUnit != units.end() && goToUnit->second->faction == coordinator.a_f_id)
                        {
                            coordinate dest = getCurrentCenter();

                            CommandOrder co;
                            co.command = Command::SetUnitDestinationOrder;
                            co.parameters.spawnid   = goToUnit->second->id;
                            co.parameters.factionid = coordinator.a_f_id;
                            co.parameters.latitude  = dest.lat;
                            co.parameters.longitude = dest.lon;
                            coordinator.push(co);
                        }
                        goToMode = false;
                    }
                    // The GoTo-target click is consumed above: it must not fall through
                    // and open the city screen (or select another unit) when the chosen
                    // destination is a city tile.
                    else if (mods & GLFW_MOD_SHIFT)
                    {
                        zoommapin();
                    } else {
                        // A click that opens a city's UI must NOT also activate whatever
                        // unit happens to be stationed on that tile (previously the units
                        // loop below ran unconditionally too): stationed units are now
                        // selected from inside the city screen instead (its "Units" box,
                        // cityscreenui.cpp), so the map click here does one or the other.
                        bool openedCityUI = false;

                        coordinate co = getCurrentCenter();
                        // @NOTE: We needed to center the map always in the same value for the cities and transform that
                        //    into the screen coordinates.
                        MapScreenCoordinate c2 = map.worldToMap(co);
                        centermapinmap(c2.lat, c2.lon);

                        City* c = findCityAt(co.lat, co.lon);
                        if (c != nullptr)
                        {
                            if (coordinator.a_f_id == c->faction)
                            {
                                printf("City %s %d %d,%d\n",c->name, c->id, c->latitude, c->longitude);
                                controller.view = 2;
                                controller.cityid = c->id;
                                enterCityScreen();
                                openedCityUI = true;
                            } else {
                                printf("This is not your city\n"); //@FIXME debug message
                            }
                        }


                        if (!openedCityUI)
                        for (Unit* u : unitsAt(getCurrentCenter()))
                        {
                            // A working unit's availablemoves gets zeroed every turn by
                            // processWork() (bunmei.cpp), same as a fresh BuildRoadOrder
                            // etc. would: it must stay clickable regardless, exactly like
                            // a fortified/sentried unit (whose moves also just sit there).
                            if (coordinator.a_f_id == u->faction && (u->availablemoves>0 || u->isWorking()))
                            {
                                printf("Unit %s %d %d,%d\n",u->name, u->id, u->latitude, u->longitude);

                                // Command pattern: selecting a unit is a game action, so
                                // it goes through the queue like every other one rather
                                // than calling engine.cpp:activateUnit() from here --
                                // the AI and a remote player have no other way in. The
                                // test above stays as the LOCAL hint that produces the
                                // "not your unit" message; the handler re-checks
                                // ownership itself, because that is the half that has to
                                // hold when the caller is across a network.
                                CommandOrder co;
                                co.command = Command::ActivateUnitOrder;
                                co.parameters.spawnid   = u->id;
                                co.parameters.factionid = coordinator.a_f_id;
                                coordinator.push(co);
                                break;
                            } else {
                                printf("This is not your unit\n"); //@FIXME debug message
                            }
                        }

                    }
                }
                break;
            }
            case 2:
            {
                if (button == GLFW_MOUSE_BUTTON_LEFT)
                {
                    printf("Clicked City %d\n",controller.cityid);
                    // @NOTE: bunmei's convertToMap(x,y,32) and (x,y,16) assume mapzoom 2 and the city at
                    //   the centre of the screen.  Here the click is measured from the city itself in
                    //   world pixels, with the same two grids: whole tiles and half tiles.
                    auto cityIt = cities.find(controller.cityid);
                    if (cityIt != cities.end())
                    {
                        float dx, dy;
                        offsetFromTile(x, y, cityIt->second->latitude, cityIt->second->longitude, dx, dy);
                        coordinate c((int)floorf((dy+8)/16), (int)floorf((dx+8)/16));
                        coordinate c2((int)floorf((dy+4)/8), (int)floorf((dx+4)/8));
                        printf("Location on the World Map (Lat,Lon)= (%d,%d)\n",c.lat,c.lon);
                        // The production arrows are 7 px icons, finer than both grids.
                        if (!clickOnProductionArrow(cityIt->second, dx, dy))
                            clickOnCityScreen(c.lat,c.lon, c2.lat, c2.lon, (mods & GLFW_MOD_CONTROL) != 0);
                    }
                }
            }
            break;
            case 4:
            {
                if (button == GLFW_MOUSE_BUTTON_LEFT)
                {
                    // Same grids as the city screen (case 2), measured from the traded city.
                    auto cityIt = cities.find(controller.cityid);
                    if (cityIt != cities.end())
                    {
                        float dx, dy;
                        offsetFromTile(x, y, cityIt->second->latitude, cityIt->second->longitude, dx, dy);
                        coordinate c((int)floorf((dy+8)/16), (int)floorf((dx+8)/16));
                        coordinate c2((int)floorf((dy+4)/8), (int)floorf((dx+4)/8));
                        clickOnCommerceScreen(c.lat,c.lon, c2.lat, c2.lon);
                    }
                }
            }
            break;
            case 7:
            {
                // A click on a resource row opens the cities that hold it (view 8).
                if (button == GLFW_MOUSE_BUTTON_LEFT)
                {
                    // x,y are window pixels, the window shows the whole 1200x800 HUD (dialog.cpp).
                    int ww, wh;
                    glfwGetWindowSize(glfwGetCurrentContext(), &ww, &wh);
                    int id = marketResourceAt(x / (ww*1.0f) * 1200, y / (wh*1.0f) * 800);
                    if (id != 0)
                    {
                        controller.marketresource = id;
                        controller.view = 8;
                    }
                }
            }
            break;
            case 8:
            {
                if (button == GLFW_MOUSE_BUTTON_LEFT)
                    controller.view = 7;
            }
            break;
            default:
            break;
        }
    }
}
