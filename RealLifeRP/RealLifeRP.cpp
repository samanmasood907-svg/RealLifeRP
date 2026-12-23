#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "user32.lib")

typedef int Ped;
typedef int Vehicle;
typedef unsigned int Hash;
typedef unsigned long long uint64;
struct Vector3 { float x, y, z; };

namespace shv {
    using FnVoid = void(*)();
    using FnScriptReg = void(*)(HMODULE, FnVoid);
    using FnScriptUnreg = void(*)(HMODULE);
    using FnWait = void(*)(DWORD);
    using FnNativeInit = void(*)(uint64);
    using FnNativePush64 = void(*)(uint64);
    using FnNativeCall = uint64*(*)();

    static HMODULE mod() {
        static HMODULE m = GetModuleHandleA("ScriptHookV.dll");
        return m;
    }
    static void wait(DWORD ms) {
        static auto fn = mod() ? reinterpret_cast<FnWait>(GetProcAddress(mod(), "?scriptWait@@YAXK@Z")) : nullptr;
        if (fn) fn(ms); else Sleep(ms);
    }
    static void init(uint64 h) {
        static auto fn = mod() ? reinterpret_cast<FnNativeInit>(GetProcAddress(mod(), "?nativeInit@@YAX_K@Z")) : nullptr;
        if (fn) fn(h);
    }
    template <typename T>
    static void push(T v) {
        static auto fn = mod() ? reinterpret_cast<FnNativePush64>(GetProcAddress(mod(), "?nativePush64@@YAX_K@Z")) : nullptr;
        uint64 raw = 0;
        std::memcpy(&raw, &v, sizeof(T) < sizeof(raw) ? sizeof(T) : sizeof(raw));
        if (fn) fn(raw);
    }
    template <typename R>
    static R call() {
        static auto fn = mod() ? reinterpret_cast<FnNativeCall>(GetProcAddress(mod(), "?nativeCall@@YAPEA_KXZ")) : nullptr;
        if (!fn) return R{};
        uint64* res = fn();
        R out{};
        if (res) std::memcpy(&out, res, sizeof(R));
        return out;
    }
    template <>
    inline void call<void>() {
        static auto fn = mod() ? reinterpret_cast<FnNativeCall>(GetProcAddress(mod(), "?nativeCall@@YAPEA_KXZ")) : nullptr;
        if (fn) fn();
    }
    template <typename R, typename... Args>
    static R invoke(uint64 h, Args... args) {
        init(h);
        (push(args), ...);
        return call<R>();
    }
}

#define WAIT(ms) shv::wait(ms)
namespace UI {
    static void SET_TEXT_FONT(int f) { shv::invoke<void>(0x66E0276CC5F6B9DAULL, f); }
    static void SET_TEXT_SCALE(float a, float b) { shv::invoke<void>(0x07C837F9A01C34C9ULL, a, b); }
    static void SET_TEXT_COLOUR(int r, int g, int b, int a) { shv::invoke<void>(0xBE6B23FFA53FB442ULL, r, g, b, a); }
    static void SET_TEXT_CENTRE(bool c) { shv::invoke<void>(0xC02F4DBFB51D988BULL, c ? 1 : 0); }
    static void SET_TEXT_OUTLINE() { shv::invoke<void>(0x2513DFB0FB8400FEULL); }
    static void BEGIN_TEXT_COMMAND_DISPLAY_TEXT(const char* t) { shv::invoke<void>(0x25FBB336DF1804CBULL, t); }
    static void ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(char* s) { shv::invoke<void>(0x6C188BE134E074AAULL, s); }
    static void END_TEXT_COMMAND_DISPLAY_TEXT(float x, float y) { shv::invoke<void>(0xCD015E5BB0D96A57ULL, x, y, 0); }
}
namespace GRAPHICS {
    static void DRAW_RECT(float x, float y, float w, float h, int r, int g, int b, int a) {
        shv::invoke<void>(0x3A618A217E5154F0ULL, x, y, w, h, r, g, b, a, 0);
    }
    static bool GET_SCREEN_COORD_FROM_WORLD_COORD(float x, float y, float z, float* sx, float* sy) {
        return shv::invoke<int>(0x34E82F05DF2974F5ULL, x, y, z, sx, sy) != 0;
    }
}
namespace GAMEPLAY {
    static Hash GET_HASH_KEY(char* s) { return shv::invoke<Hash>(0xD24D37CC275948CCULL, s); }
    static float GET_DISTANCE_BETWEEN_COORDS(float x1, float y1, float z1, float x2, float y2, float z2, bool z) {
        return shv::invoke<float>(0xF1B760881820C952ULL, x1, y1, z1, x2, y2, z2, z ? 1 : 0);
    }
    static void DISPLAY_ONSCREEN_KEYBOARD(int t, char* w, char* p, char* d, char* e1, char* e2, char* e3, int m) {
        shv::invoke<void>(0x00DC833F2568DBF6ULL, t, w, p, d, e1, e2, e3, m);
    }
    static int UPDATE_ONSCREEN_KEYBOARD() { return shv::invoke<int>(0x0CF2B696BBF945AEULL); }
    static char* GET_ONSCREEN_KEYBOARD_RESULT() { return shv::invoke<char*>(0x8362B09B91893647ULL); }
}
namespace STREAMING {
    static bool IS_MODEL_IN_CDIMAGE(Hash h) { return shv::invoke<int>(0x35B9E0803292B641ULL, h) != 0; }
    static bool IS_MODEL_A_VEHICLE(Hash h) { return shv::invoke<int>(0x19AAC8F07BFEC53EULL, h) != 0; }
    static void REQUEST_MODEL(Hash h) { shv::invoke<void>(0x963D27A58DF860ACULL, h); }
    static bool HAS_MODEL_LOADED(Hash h) { return shv::invoke<int>(0x98A4EB5D89A0C952ULL, h) != 0; }
    static void SET_MODEL_AS_NO_LONGER_NEEDED(Hash h) { shv::invoke<void>(0xE532F5D78798DAABULL, h); }
}
namespace VEHICLE {
    static Vehicle CREATE_VEHICLE(Hash h, float x, float y, float z, float hd, bool net, bool sc) {
        return shv::invoke<Vehicle>(0xAF35D0D2583051B0ULL, h, x, y, z, hd, net ? 1 : 0, sc ? 1 : 0, 0);
    }
    static void SET_VEHICLE_NUMBER_PLATE_TEXT(Vehicle v, char* s) { shv::invoke<void>(0x95A88F0B409CDA47ULL, v, s); }
    static bool IS_ANY_VEHICLE_NEAR_POINT(float x, float y, float z, float r) {
        return shv::invoke<int>(0x61E1DD6125A3EEE6ULL, x, y, z, r) != 0;
    }
}
namespace ENTITY {
    static bool DOES_ENTITY_EXIST(int e) { return shv::invoke<int>(0x7239B21A38F536BAULL, e) != 0; }
    static bool IS_ENTITY_DEAD(int e) { return shv::invoke<int>(0x5F9532F3B5CC2551ULL, e, 0) != 0; }
    static Vector3 GET_ENTITY_COORDS(int e, bool alive) {
        struct AlignVec { float x; uint32_t px; float y; uint32_t py; float z; uint32_t pz; };
        AlignVec av = shv::invoke<AlignVec>(0x3FEF770D40960D5AULL, e, alive ? 1 : 0);
        return { av.x, av.y, av.z };
    }
}
namespace PLAYER {
    static int PLAYER_ID() { return shv::invoke<int>(0x4F8644AF03D0E0D6ULL); }
    static Ped PLAYER_PED_ID() { return shv::invoke<Ped>(0xD80958FC74E988A6ULL); }
    static Ped GET_PLAYER_PED(int p) { return shv::invoke<Ped>(0x43A66C31C68491C0ULL, p); }
    static const char* GET_PLAYER_NAME(int p) { return shv::invoke<const char*>(0x6D0DE6A7B5DA71F8ULL, p); }
}
namespace NETWORK {
    static bool NETWORK_IS_PLAYER_ACTIVE(int p) { return shv::invoke<int>(0xB8DFD30D6973E135ULL, p) != 0; }
    static int NETWORK_PLAYER_INDEX_TO_INT(int p) { return p; }
}

void ScriptMain();
BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        if (HMODULE m = shv::mod()) {
            if (auto reg = reinterpret_cast<shv::FnScriptReg>(GetProcAddress(m, "?scriptRegister@@YAXPEAUHINSTANCE__@@P6AXXZ@Z")))
                reg(hModule, ScriptMain);
        }
    } else if (reason == DLL_PROCESS_DETACH) {
        if (HMODULE m = shv::mod()) {
            if (auto unreg = reinterpret_cast<shv::FnScriptUnreg>(GetProcAddress(m, "?scriptUnregister@@YAXPEAUHINSTANCE__@@@Z")))
                unreg(hModule);
        }
    }
    return TRUE;
}
struct ShopCar { std::string category, name, model; int price; };
struct SlotPos { float x, y, z, h; };
struct ParkingLot { const char* label; float x, y, z; SlotPos slots[3]; };

static const char* g_ServerName = "REALLIFE RP";
static const char* g_ServerHost = "127.0.0.1";
static const int g_ServerPort = 7788;
static std::string g_PlayerId = "1", g_RPName = "", g_StatusMsg = "", g_ActivePlate = "";
static int g_Cash = 30000, g_MenuMode = 0;
static bool g_Joined = false, g_KeyboardOpen = false, g_MenuOpen = false;
static size_t g_MenuIndex = 0;
static DWORD g_StatusUntil = 0;
static Vehicle g_ActiveVeh = 0;
static std::vector<ShopCar> g_Catalog;

static const ParkingLot g_Parkings[] = {
    { "Legion Square", 215.1f, -810.0f, 30.7f, { {222.0f, -804.0f, 30.6f, 250.0f}, {225.5f, -795.0f, 30.6f, 250.0f}, {229.0f, -786.0f, 30.6f, 250.0f} } },
    { "Mission Row", 425.0f, -996.0f, 29.3f, { {431.0f, -1013.0f, 28.8f, 90.0f}, {438.0f, -1013.0f, 28.8f, 90.0f}, {445.0f, -1013.0f, 28.8f, 90.0f} } },
    { "Del Perro Pier", -1606.0f, -985.0f, 13.0f, { {-1598.0f, -992.0f, 13.0f, 140.0f}, {-1592.0f, -998.0f, 13.0f, 140.0f}, {-1586.0f, -1004.0f, 13.0f, 140.0f} } },
    { "LSIA Airport", -1034.0f, -2733.0f, 20.1f, { {-1025.0f, -2726.0f, 20.1f, 240.0f}, {-1019.0f, -2722.0f, 20.1f, 240.0f}, {-1013.0f, -2718.0f, 20.1f, 240.0f} } },
    { "Sandy Shores", 1737.0f, 3709.0f, 34.1f, { {1729.0f, 3704.0f, 34.1f, 20.0f}, {1723.0f, 3701.0f, 34.1f, 20.0f}, {1717.0f, 3698.0f, 34.1f, 20.0f} } },
    { "Paleto Bay", 107.0f, 6612.0f, 31.8f, { {115.0f, 6606.0f, 31.8f, 225.0f}, {121.0f, 6600.0f, 31.8f, 225.0f}, {127.0f, 6594.0f, 31.8f, 225.0f} } }
};
static const Vector3 g_DealerPos = { -33.7f, -1102.0f, 26.4f };
static const Vector3 g_ImpoundPos = { 409.0f, -1623.0f, 29.3f };

static void Notify(const std::string& msg, DWORD ms = 3500) { g_StatusMsg = msg; g_StatusUntil = GetTickCount() + ms; }
static std::string JsonEscape(const std::string& s) {
    std::string out;
    for (char c : s) { if (c == '"' || c == '\\') out.push_back('\\'); if (c != '\n' && c != '\r') out.push_back(c); }
    return out;
}
static std::string SendServerJson(const std::string& jsonLine) {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return "";
    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) { WSACleanup(); return ""; }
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
        if (n > 0) { buf[n] = '\0'; reply = buf; }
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
    return (end == std::string::npos) ? "" : json.substr(pos, end - pos);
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
        std::string p;
        if (std::getline(ss, c.category, ',') && std::getline(ss, c.name, ',') &&
            std::getline(ss, c.model, ',') && std::getline(ss, p, ',')) {
            c.price = std::atoi(p.c_str());
            g_Catalog.push_back(c);
        }
    }
}
static void DrawText2D(float x, float y, float scale, const char* text, int r, int g, int b, int a, bool center) {
    UI::SET_TEXT_FONT(4); UI::SET_TEXT_SCALE(scale, scale); UI::SET_TEXT_COLOUR(r, g, b, a);
    UI::SET_TEXT_CENTRE(center); UI::SET_TEXT_OUTLINE();
    UI::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
    UI::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(const_cast<char*>(text));
    UI::END_TEXT_COMMAND_DISPLAY_TEXT(x, y);
}
static Vehicle SpawnModelAt(const std::string& model, const std::string& plate, SlotPos slot) {
    Hash hash = GAMEPLAY::GET_HASH_KEY(const_cast<char*>(model.c_str()));
    if (!STREAMING::IS_MODEL_IN_CDIMAGE(hash) || !STREAMING::IS_MODEL_A_VEHICLE(hash)) return 0;
    STREAMING::REQUEST_MODEL(hash);
    DWORD start = GetTickCount();
    while (!STREAMING::HAS_MODEL_LOADED(hash) && GetTickCount() - start < 3000) WAIT(0);
    if (!STREAMING::HAS_MODEL_LOADED(hash)) return 0;
    Vehicle v = VEHICLE::CREATE_VEHICLE(hash, slot.x, slot.y, slot.z, slot.h, true, false);
    if (!plate.empty()) VEHICLE::SET_VEHICLE_NUMBER_PLATE_TEXT(v, const_cast<char*>(plate.c_str()));
    STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(hash);
    return v;
}
static SlotPos FindFreeSlot(const ParkingLot& lot) {
    for (int i = 0; i < 3; ++i)
        if (!VEHICLE::IS_ANY_VEHICLE_NEAR_POINT(lot.slots[i].x, lot.slots[i].y, lot.slots[i].z, 2.4f)) return lot.slots[i];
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
    if (!g_StatusMsg.empty() && GetTickCount() < g_StatusUntil)
        DrawText2D(0.5f, 0.88f, 0.36f, g_StatusMsg.c_str(), 255, 230, 120, 255, true);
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
    if (g_ActiveVeh != 0 && !g_ActivePlate.empty() && (!ENTITY::DOES_ENTITY_EXIST(g_ActiveVeh) || ENTITY::IS_ENTITY_DEAD(g_ActiveVeh))) {
        std::string req = std::string(R"({"cmd":"MARK_IMPOUND","player_id":")") + g_PlayerId +
            R"(","plate":")" + g_ActivePlate + R"(","reason":"destroyed"})";
        SendServerJson(req);
        Notify("Otomobil taqiyawa - nerdra bo Impound!");
        g_ActiveVeh = 0;
        g_ActivePlate.clear();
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
    if (GetAsyncKeyState(VK_UP) & 1) g_MenuIndex = (g_MenuIndex == 0) ? g_Catalog.size() - 1 : g_MenuIndex - 1;
    else if (GetAsyncKeyState(VK_DOWN) & 1) g_MenuIndex = (g_MenuIndex + 1) % g_Catalog.size();
    else if (GetAsyncKeyState(VK_RETURN) & 1) {
        std::string req = std::string(R"({"cmd":"BUY_CAR","player_id":")") + g_PlayerId + R"(","model":")" + cur.model + R"("})";
        std::string res = SendServerJson(req);
        if (res.find(R"("ok": true)") != std::string::npos || res.find(R"("ok":true)") != std::string::npos) {
            g_Cash = ExtractJsonInt(res, "cash", g_Cash - cur.price);
            std::string plate = ExtractJsonString(res, "plate");
            g_ActiveVeh = SpawnModelAt(cur.model, plate, FindFreeSlot(g_Parkings[0]));
            g_ActivePlate = plate;
            Notify("Krdra! Plate: " + plate);
            g_MenuOpen = false;
        } else Notify("Parat tawaw niya yan server daxrawa");
    } else if (GetAsyncKeyState(VK_BACK) & 1) g_MenuOpen = false;
}
void ScriptMain() {
    LoadCatalog();
    while (true) {
        if (!g_Joined) {
            GRAPHICS::DRAW_RECT(0.5f, 0.5f, 0.36f, 0.16f, 10, 12, 18, 225);
            DrawText2D(0.5f, 0.445f, 0.50f, g_ServerName, 0, 210, 255, 255, true);
            DrawText2D(0.5f, 0.505f, 0.33f, "Nawe RP bnusa bo chwnazhurawa", 240, 240, 240, 255, true);
            if (!g_KeyboardOpen) {
                GAMEPLAY::DISPLAY_ONSCREEN_KEYBOARD(1, const_cast<char*>("FMMC_KEY_TIP8"), const_cast<char*>(""),
                    const_cast<char*>(""), const_cast<char*>(""), const_cast<char*>(""), const_cast<char*>(""), 24);
                g_KeyboardOpen = true;
            } else {
                int st = GAMEPLAY::UPDATE_ONSCREEN_KEYBOARD();
                if (st == 1 || st == 2 || st == 3) {
                    char* txt = (st == 1) ? GAMEPLAY::GET_ONSCREEN_KEYBOARD_RESULT() : nullptr;
                    g_RPName = (txt && txt[0] != '\0') ? txt : "Citizen";
                    g_PlayerId = std::to_string(NETWORK::NETWORK_PLAYER_INDEX_TO_INT(PLAYER::PLAYER_ID()) + 1);
                    std::string joinJson = std::string(R"({"cmd":"JOIN","player_id":")") + g_PlayerId +
                        R"(","name":")" + JsonEscape(g_RPName) + R"("})";
                    std::string res = SendServerJson(joinJson);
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
        if (GetAsyncKeyState(VK_F6) & 1) { g_MenuOpen = !g_MenuOpen; g_MenuMode = 0; }
        if ((GetAsyncKeyState(VK_F7) & 1) && !g_ActivePlate.empty()) {
            std::string impJson = std::string(R"({"cmd":"CLAIM_IMPOUND","player_id":")") + g_PlayerId +
                R"(","plate":")" + g_ActivePlate + R"("})";
            std::string res = SendServerJson(impJson);
            if (res.find(R"("ok": true)") != std::string::npos || res.find(R"("ok":true)") != std::string::npos) {
                g_Cash = ExtractJsonInt(res, "cash", g_Cash);
                SlotPos impSlot = { g_ImpoundPos.x, g_ImpoundPos.y, g_ImpoundPos.z, 0.0f };
                g_ActiveVeh = SpawnModelAt(ExtractJsonString(res, "model"), g_ActivePlate, impSlot);
                Notify("Otomobil la Impound garandrayawa!");
            } else Notify("Impound amada niya yan parat tawaw niya");
        }
        if (g_MenuOpen && g_MenuMode == 0) DrawDealershipMenu();
        WAIT(0);
    }
}
