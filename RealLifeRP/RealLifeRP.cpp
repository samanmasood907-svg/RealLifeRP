#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include "script.h"
#include "natives.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#pragma comment(lib, "ws2_32.lib")

struct ShopCar {
    std::string category;
    std::string name;
    std::string model;
    int price;
};

struct SlotPos {
    float x, y, z, h;
};

struct ParkingLot {
    const char* label;
    float x, y, z;
    SlotPos slots[3];
};

static const char* g_ServerName = "REALLIFE RP";
static const char* g_ServerHost = "127.0.0.1";
static const int g_ServerPort = 7788;

static std::string g_PlayerId = "1";
static std::string g_RPName = "";
static int g_Cash = 30000;
static bool g_Joined = false;
static bool g_KeyboardOpen = false;

static bool g_MenuOpen = false;
static int g_MenuMode = 0; // 0 = Dealership, 1 = Parking
static size_t g_MenuIndex = 0;
static std::string g_StatusMsg = "";
static DWORD g_StatusUntil = 0;

static Vehicle g_ActiveVeh = 0;
static std::string g_ActivePlate = "";
static std::vector<ShopCar> g_Catalog;

static const ParkingLot g_Parkings[] = {
    {
        "Legion Square", 215.1f, -810.0f, 30.7f,
        { {222.0f, -804.0f, 30.6f, 250.0f}, {225.5f, -795.0f, 30.6f, 250.0f}, {229.0f, -786.0f, 30.6f, 250.0f} }
    },
    {
        "Mission Row", 425.0f, -996.0f, 29.3f,
        { {431.0f, -1013.0f, 28.8f, 90.0f}, {438.0f, -1013.0f, 28.8f, 90.0f}, {445.0f, -1013.0f, 28.8f, 90.0f} }
    },
    {
        "Del Perro Pier", -1606.0f, -985.0f, 13.0f,
        { {-1598.0f, -992.0f, 13.0f, 140.0f}, {-1592.0f, -998.0f, 13.0f, 140.0f}, {-1586.0f, -1004.0f, 13.0f, 140.0f} }
    },
    {
        "LSIA Airport", -1034.0f, -2733.0f, 20.1f,
        { {-1025.0f, -2726.0f, 20.1f, 240.0f}, {-1019.0f, -2722.0f, 20.1f, 240.0f}, {-1013.0f, -2718.0f, 20.1f, 240.0f} }
    },
    {
        "Sandy Shores", 1737.0f, 3709.0f, 34.1f,
        { {1729.0f, 3704.0f, 34.1f, 20.0f}, {1723.0f, 3701.0f, 34.1f, 20.0f}, {1717.0f, 3698.0f, 34.1f, 20.0f} }
    },
    {
        "Paleto Bay", 107.0f, 6612.0f, 31.8f,
        { {115.0f, 6606.0f, 31.8f, 225.0f}, {121.0f, 6600.0f, 31.8f, 225.0f}, {127.0f, 6594.0f, 31.8f, 225.0f} }
    }
};

static const Vector3 g_DealerPos = { -33.7f, -1102.0f, 26.4f };
static const Vector3 g_ImpoundPos = { 409.0f, -1623.0f, 29.3f };

static void Notify(const std::string& msg, DWORD ms = 3500) {
    g_StatusMsg = msg;
    g_StatusUntil = GetTickCount() + ms;
}

static std::string JsonEscape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '"' || c == '\\') out.push_back('\\');
        if (c != '\n' && c != '\r') out.push_back(c);
    }
    return out;
}

static std::string SendServerJson(const std::string& jsonLine) {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return "";

    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        WSACleanup();
        return "";
    }

    DWORD timeout = 1200;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<u_short>(g_ServerPort));
    inet_pton(AF_INET, g_ServerHost, &addr.sin_addr);

    std::string reply;
    if (connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0) {
        std::string payload = jsonLine + "\n";
        send(sock, payload.c_str(), static_cast<int>(payload.size()), 0);
        char buf[4096];
        int n = recv(sock, buf, sizeof(buf) - 1, 0);
        if (n > 0) {
            buf[n] = '\0';
            reply = buf;
        }
    }

    closesocket(sock);
    WSACleanup();
    return reply;
}

static std::string ExtractJsonString(const std::string& json, const char* key) {
    std::string pat = std::string("\"") + key + "\":\"";
    size_t pos = json.find(pat);
    if (pos == std::string::npos) return "";
    pos += pat.size();
    size_t end = json.find('"', pos);
    if (end == std::string::npos) return "";
    return json.substr(pos, end - pos);
}

static int ExtractJsonInt(const std::string& json, const char* key, int fallback) {
    std::string pat = std::string("\"") + key + "\":";
    size_t pos = json.find(pat);
    if (pos == std::string::npos) return fallback;
    pos += pat.size();
    while (pos < json.size() && json[pos] == ' ') ++pos;
    return std::atoi(json.c_str() + pos);
}
static void LoadCatalog() {
    g_Catalog.clear();
    std::ifstream in("vehicles.txt");
    std::string line;
    while (std::getline(in, line)) {
        std::stringstream ss(line);
        ShopCar c;
        std::string priceStr;
        if (std::getline(ss, c.category, ',') &&
            std::getline(ss, c.name, ',') &&
            std::getline(ss, c.model, ',') &&
            std::getline(ss, priceStr, ',')) {
            c.price = std::atoi(priceStr.c_str());
            g_Catalog.push_back(c);
        }
    }
}

static void DrawText2D(float x, float y, float scale, const char* text, int r, int g, int b, int a, bool center) {
    UI::SET_TEXT_FONT(4);
    UI::SET_TEXT_SCALE(scale, scale);
    UI::SET_TEXT_COLOUR(r, g, b, a);
    UI::SET_TEXT_CENTRE(center);
    UI::SET_TEXT_OUTLINE();
    UI::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
    UI::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(const_cast<char*>(text));
    UI::END_TEXT_COMMAND_DISPLAY_TEXT(x, y);
}

static Vehicle SpawnModelAt(const std::string& model, const std::string& plate, SlotPos slot) {
    Hash hash = GAMEPLAY::GET_HASH_KEY(const_cast<char*>(model.c_str()));
    if (!STREAMING::IS_MODEL_IN_CDIMAGE(hash) || !STREAMING::IS_MODEL_A_VEHICLE(hash)) {
        return 0;
    }
    STREAMING::REQUEST_MODEL(hash);
    DWORD start = GetTickCount();
    while (!STREAMING::HAS_MODEL_LOADED(hash) && GetTickCount() - start < 3000) {
        WAIT(0);
    }
    if (!STREAMING::HAS_MODEL_LOADED(hash)) return 0;

    Vehicle v = VEHICLE::CREATE_VEHICLE(hash, slot.x, slot.y, slot.z, slot.h, true, false);
    if (!plate.empty()) {
        VEHICLE::SET_VEHICLE_NUMBER_PLATE_TEXT(v, const_cast<char*>(plate.c_str()));
    }
    STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(hash);
    return v;
}

static SlotPos FindFreeSlot(const ParkingLot& lot) {
    for (int i = 0; i < 3; ++i) {
        if (!VEHICLE::IS_ANY_VEHICLE_NEAR_POINT(lot.slots[i].x, lot.slots[i].y, lot.slots[i].z, 2.4f)) {
            return lot.slots[i];
        }
    }
    return lot.slots[0];
}

static void DrawHUDAndTags() {
    GRAPHICS::DRAW_RECT(0.875f, 0.068f, 0.22f, 0.095f, 12, 14, 20, 200);
    GRAPHICS::DRAW_RECT(0.875f, 0.020f, 0.22f, 0.004f, 0, 195, 255, 255);

    char top[96], mid[96], bot[96];
    std::snprintf(top, sizeof(top), "%s  |  ID: %s", g_ServerName, g_PlayerId.c_str());
    std::snprintf(mid, sizeof(mid), "NAME: %s", g_RPName.c_str());
    std::snprintf(bot, sizeof(bot), "CASH: $%d", g_Cash);

    DrawText2D(0.875f, 0.028f, 0.34f, top, 0, 210, 255, 255, true);
    DrawText2D(0.875f, 0.056f, 0.32f, mid, 255, 255, 255, 255, true);
    DrawText2D(0.875f, 0.082f, 0.32f, bot, 110, 240, 140, 255, true);

    if (!g_StatusMsg.empty() && GetTickCount() < g_StatusUntil) {
        DrawText2D(0.5f, 0.88f, 0.36f, g_StatusMsg.c_str(), 255, 230, 120, 255, true);
    }

    Ped myPed = PLAYER::PLAYER_PED_ID();
    Vector3 myPos = ENTITY::GET_ENTITY_COORDS(myPed, true);
    for (int i = 0; i < 32; ++i) {
        if (!NETWORK::NETWORK_IS_PLAYER_ACTIVE(i)) continue;
        Ped ped = PLAYER::GET_PLAYER_PED(i);
        if (!ENTITY::DOES_ENTITY_EXIST(ped) || ped == myPed) continue;
        Vector3 p = ENTITY::GET_ENTITY_COORDS(ped, true);
        if (GAMEPLAY::GET_DISTANCE_BETWEEN_COORDS(myPos.x, myPos.y, myPos.z, p.x, p.y, p.z, true) > 25.0f) continue;
        float sx = 0.0f, sy = 0.0f;
        if (GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(p.x, p.y, p.z + 1.15f, &sx, &sy)) {
            char tag[96];
            const char* pname = PLAYER::GET_PLAYER_NAME(i);
            std::snprintf(tag, sizeof(tag), "[%d] %s", i + 1, pname ? pname : "Citizen");
            DrawText2D(sx, sy, 0.28f, tag, 255, 255, 255, 235, true);
        }
    }
}

static void CheckVehicleDestroyed() {
    if (g_ActiveVeh != 0 && !g_ActivePlate.empty()) {
        if (!ENTITY::DOES_ENTITY_EXIST(g_ActiveVeh) || ENTITY::IS_ENTITY_DEAD(g_ActiveVeh)) {
            std::string req = "{\"cmd\":\"MARK_IMPOUND\",\"player_id\":\"" + g_PlayerId +
                "\",\"plate\":\"" + g_ActivePlate + "\",\"reason\":\"destroyed\"}";
            SendServerJson(req);
            Notify("Otomobil taqiyawa - nerdra bo Impound!");
            g_ActiveVeh = 0;
            g_ActivePlate.clear();
        }
    }
}

static void DrawDealershipMenu() {
    if (g_Catalog.empty()) return;
    if (g_MenuIndex >= g_Catalog.size()) g_MenuIndex = 0;

    GRAPHICS::DRAW_RECT(0.16f, 0.30f, 0.27f, 0.22f, 12, 14, 20, 215);
    DrawText2D(0.16f, 0.205f, 0.38f, "DEALERSHIP (UP/DOWN, ENTER)", 0, 210, 255, 255, true);

    const ShopCar& cur = g_Catalog[g_MenuIndex];
    char line1[96], line2[96];
    std::snprintf(line1, sizeof(line1), "[%s] %s", cur.category.c_str(), cur.name.c_str());
    std::snprintf(line2, sizeof(line2), "PRICE: $%d", cur.price);
    DrawText2D(0.16f, 0.265f, 0.34f, line1, 255, 255, 255, 255, true);
    DrawText2D(0.16f, 0.305f, 0.34f, line2, 120, 240, 145, 255, true);
    DrawText2D(0.16f, 0.355f, 0.28f, "BACKSPACE: Close", 200, 200, 200, 220, true);

    if (GetAsyncKeyState(VK_UP) & 1) {
        g_MenuIndex = (g_MenuIndex == 0) ? g_Catalog.size() - 1 : g_MenuIndex - 1;
    } else if (GetAsyncKeyState(VK_DOWN) & 1) {
        g_MenuIndex = (g_MenuIndex + 1) % g_Catalog.size();
    } else if (GetAsyncKeyState(VK_RETURN) & 1) {
        std::string req = "{\"cmd\":\"BUY_CAR\",\"player_id\":\"" + g_PlayerId + "\",\"model\":\"" + cur.model + "\"}";
        std::string res = SendServerJson(req);
        if (res.find("\"ok\": true") != std::string::npos || res.find("\"ok\":true") != std::string::npos) {
            g_Cash = ExtractJsonInt(res, "cash", g_Cash - cur.price);
            std::string plate = ExtractJsonString(res, "plate");
            SlotPos sp = FindFreeSlot(g_Parkings[0]);
            g_ActiveVeh = SpawnModelAt(cur.model, plate, sp);
            g_ActivePlate = plate;
            Notify("Krdra! Plate: " + plate);
            g_MenuOpen = false;
        } else {
            Notify("Parat tawaw niya yan server daxrawa");
        }
    } else if (GetAsyncKeyState(VK_BACK) & 1) {
        g_MenuOpen = false;
    }
}

void ScriptMain() {
    LoadCatalog();

    while (true) {
        if (!g_Joined) {
            GRAPHICS::DRAW_RECT(0.5f, 0.5f, 0.36f, 0.16f, 10, 12, 18, 225);
            DrawText2D(0.5f, 0.445f, 0.50f, g_ServerName, 0, 210, 255, 255, true);
            DrawText2D(0.5f, 0.505f, 0.33f, "Nawe RP bnusa bo chwnazhurawa", 240, 240, 240, 255, true);

            if (!g_KeyboardOpen) {
                GAMEPLAY::DISPLAY_ONSCREEN_KEYBOARD(
                    1,
                    const_cast<char*>("FMMC_KEY_TIP8"),
                    const_cast<char*>(""),
                    const_cast<char*>(""),
                    const_cast<char*>(""),
                    const_cast<char*>(""),
                    const_cast<char*>(""),
                    24
                );
                g_KeyboardOpen = true;
            } else {
                int st = GAMEPLAY::UPDATE_ONSCREEN_KEYBOARD();
                if (st == 1 || st == 2 || st == 3) {
                    char* txt = (st == 1) ? GAMEPLAY::GET_ONSCREEN_KEYBOARD_RESULT() : nullptr;
                    g_RPName = (txt && txt[0] != '\0') ? txt : "Citizen";
                    int idNum = NETWORK::NETWORK_PLAYER_INDEX_TO_INT(PLAYER::PLAYER_ID()) + 1;
                    g_PlayerId = std::to_string(idNum);

                    std::string req = "{\"cmd\":\"JOIN\",\"player_id\":\"" + g_PlayerId +
                        "\",\"name\":\"" + JsonEscape(g_RPName) + "\"}";
                    std::string res = SendServerJson(req);
                    g_Cash = ExtractJsonInt(res, "cash", 30000);
                    g_Joined = true;
                    g_KeyboardOpen = false;
                }
            }
            WAIT(0);
            continue;
        }

        DrawHUDAndTags();
        CheckVehicleDestroyed();

        if (GetAsyncKeyState(VK_F6) & 1) {
            g_MenuOpen = !g_MenuOpen;
            g_MenuMode = 0;
        }
        if (GetAsyncKeyState(VK_F7) & 1 && !g_ActivePlate.empty()) {
            std::string req = "{\"cmd\":\"CLAIM_IMPOUND\",\"player_id\":\"" + g_PlayerId +
                "\",\"plate\":\"" + g_ActivePlate + "\"}";
            std::string res = SendServerJson(req);
            if (res.find("\"ok\": true") != std::string::npos || res.find("\"ok\":true") != std::string::npos) {
                g_Cash = ExtractJsonInt(res, "cash", g_Cash);
                std::string model = ExtractJsonString(res, "model");
                SlotPos impSlot = { g_ImpoundPos.x, g_ImpoundPos.y, g_ImpoundPos.z, 0.0f };
                g_ActiveVeh = SpawnModelAt(model, g_ActivePlate, impSlot);
                Notify("Otomobil la Impound garandrayawa!");
            } else {
                Notify("Impound amada niya yan parat tawaw niya");
            }
        }

        if (g_MenuOpen && g_MenuMode == 0) {
            DrawDealershipMenu();
        }

        WAIT(0);
    }
}
