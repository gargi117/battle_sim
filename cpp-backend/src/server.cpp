#include "../external/httplib.h"  // cpp-httplib single header
#include "../external/json.hpp"   // nlohmann/json single header
#include "GameEngine.h"
#include <iostream>
#include <string>

// Ensure nlohmann namespace is available
namespace nlohmann {}
using json = nlohmann::json;

int main() {
    namespace httplib {}
    httplib::Server svr;

    // Create single global engine instance
    GameEngine engine(Player("A", 3), Player("B", 2));

    // OPTIONS for CORS preflight
    svr.Options(R"(.*)", [](const httplib::Request&, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
        res.status = 200;
    });

    // Start a new game
    svr.Post("/new_game", [&](const httplib::Request& req, httplib::Response& res) {
        try {
            auto j = json::parse(req.body);
            std::string aName = j.value("aName", "A");
            std::string bName = j.value("bName", "B");
            int aLevel = j.value("aLevel", 1);
            int bLevel = j.value("bLevel", 1);

            Player A(aName, aLevel);
            Player B(bName, bLevel);
            engine.reset(std::move(A), std::move(B));

            json resp = { {"ok", true} };
            res.set_header("Access-Control-Allow-Origin", "*");
            res.set_content(resp.dump(), "application/json");
        } catch (...) {
            json resp = { {"ok", false}, {"error", "invalid request"} };
            res.set_header("Access-Control-Allow-Origin", "*");
            res.set_content(resp.dump(), "application/json");
        }
    });

    // Get current game state
    svr.Get("/state", [&](const httplib::Request&, httplib::Response& res) {
        json j;
        auto packP = [](const Player& p) {
            json pj;
            pj["name"] = p.name;
            pj["level"] = p.level;
            pj["hp"] = p.hp;
            pj["maxHP"] = p.maxHP;
            pj["mp"] = p.mp;
            pj["maxMP"] = p.maxMP;
            pj["xp"] = p.xp;
            pj["attacks"] = json::array();
            for (const auto& a : p.attacks) {
                json aj;
                aj["name"] = a.name;
                aj["damage"] = a.damage;
                aj["mpCost"] = a.mpCost;
                aj["minLevel"] = a.minLevel;
                pj["attacks"].push_back(aj);
            }
            return pj;
        };
        j["A"] = packP(engine.A);
        j["B"] = packP(engine.B);
        j["turn"] = (engine.turn == Turn::A ? "A" : "B");
        j["isOver"] = engine.isOver();
        j["log"] = engine.logLines;

        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_content(j.dump(), "application/json");
    });

    // Player attack
    svr.Post("/attack", [&](const httplib::Request& req, httplib::Response& res) {
        try {
            auto j = json::parse(req.body);
            std::string who = j.value("who", "A");
            int idx = j.value("index", 0);

            bool ok = engine.performAttack(who == "A" ? Turn::A : Turn::B, idx);
            json resp = { {"ok", ok}, {"lastLog", engine.getLastLog()}, {"isOver", engine.isOver()} };

            res.set_header("Access-Control-Allow-Origin", "*");
            res.set_content(resp.dump(), "application/json");
        } catch (...) {
            json resp = { {"ok", false}, {"error", "invalid request"} };
            res.set_header("Access-Control-Allow-Origin", "*");
            res.set_content(resp.dump(), "application/json");
        }
    });

    // AI move
    svr.Post("/ai_move", [&](const httplib::Request&, httplib::Response& res) {
        if (engine.isOver()) {
            json resp = { {"ok", false}, {"error", "game over"} };
            res.set_header("Access-Control-Allow-Origin", "*");
            res.set_content(resp.dump(), "application/json");
            return;
        }
        if (engine.turn != Turn::B) {
            json resp = { {"ok", false}, {"error", "not AI turn"} };
            res.set_header("Access-Control-Allow-Origin", "*");
            res.set_content(resp.dump(), "application/json");
            return;
        }
        int choice = engine.chooseAIAttack();
        bool ok = engine.performAttack(Turn::B, choice);

        json resp = { {"ok", ok}, {"idx", choice}, {"lastLog", engine.getLastLog()}, {"isOver", engine.isOver()} };
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_content(resp.dump(), "application/json");
    });

    // Reset game
    svr.Post("/reset", [&](const httplib::Request&, httplib::Response& res) {
        engine.resetToFull();
        json resp = { {"ok", true} };
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_content(resp.dump(), "application/json");
    });

    std::cout << "Starting server at http://localhost:8080\n";
    svr.listen("0.0.0.0", 8080);

    return 0;
}
