import json
import os
import random
import socket
import threading
import time

HOST = "0.0.0.0"
PORT = 7788
STATE_FILE = "realliferp_state.json"
CATALOG_FILE = "vehicles.txt"

STARTING_CASH = 30000
TRANSFER_FEE_RATE = 0.05
QUICK_SELL_RATE = 0.50
TRADE_MIN_RATE = 0.50
TRADE_MAX_RATE = 1.30
IMPOUND_DESTROY_WAIT = 180   # 3 خولەک
IMPOUND_POLICE_WAIT = 600    # 10 خولەک
SPAWN_COOLDOWN = 20          # 20 چرکە

LOCK = threading.Lock()


def load_catalog():
    catalog = {}
    if not os.path.exists(CATALOG_FILE):
        return catalog
    with open(CATALOG_FILE, "r", encoding="utf-8") as f:
        for line in f:
            parts = [p.strip() for p in line.strip().split(",")]
            if len(parts) >= 4:
                cat, display, model, price = parts[:4]
                catalog[model] = {
                    "category": cat,
                    "name": display,
                    "model": model,
                    "price": int(price),
                }
    return catalog


def load_state():
    if os.path.exists(STATE_FILE):
        with open(STATE_FILE, "r", encoding="utf-8") as f:
            return json.load(f)
    return {"players": {}, "vehicles": {}, "offers": {}}


def save_state(state):
    tmp = STATE_FILE + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(state, f, ensure_ascii=False, indent=2)
    os.replace(tmp, STATE_FILE)


CATALOG = load_catalog()
STATE = load_state()


def make_plate():
    while True:
        plate = f"KRD{random.randint(1000, 9999)}"
        if plate not in STATE["vehicles"]:
            return plate


def calc_impound_fee(base_price):
    fee = int(base_price * 0.015)
    return max(2500, min(50000, fee))


def handle_request(req):
    cmd = req.get("cmd", "")
    pid = str(req.get("player_id", "")).strip()
    now = int(time.time())

    if not pid:
        return {"ok": False, "error": "MISSING_ID"}

    with LOCK:
        if cmd == "JOIN":
            name = (req.get("name") or "Citizen").strip()[:24] or "Citizen"
            player = STATE["players"].get(pid)
            if not player:
                player = {"id": pid, "name": name, "cash": STARTING_CASH, "last_spawn": 0}
                STATE["players"][pid] = player
            else:
                player["name"] = name
            save_state(STATE)
            return {"ok": True, "player": player}

        player = STATE["players"].get(pid)
        if not player:
            return {"ok": False, "error": "NOT_JOINED"}

        if cmd == "LIST_GARAGE":
            owned = [v for v in STATE["vehicles"].values() if v["owner"] == pid]
            return {"ok": True, "cash": player["cash"], "vehicles": owned}

        if cmd == "BUY_CAR":
            model = req.get("model", "")
            item = CATALOG.get(model)
            if not item:
                return {"ok": False, "error": "UNKNOWN_MODEL"}
            if player["cash"] < item["price"]:
                return {"ok": False, "error": "LOW_CASH"}
            player["cash"] -= item["price"]
            plate = make_plate()
            veh = {
                "plate": plate,
                "model": model,
                "name": item["name"],
                "base_price": item["price"],
                "owner": pid,
                "state": "Stored",
                "impound_ready": 0,
                "locked": False,
            }
            STATE["vehicles"][plate] = veh
            save_state(STATE)
            return {"ok": True, "cash": player["cash"], "vehicle": veh}

        if cmd == "SPAWN_CAR":
            plate = req.get("plate", "")
            veh = STATE["vehicles"].get(plate)
            if not veh or veh["owner"] != pid or veh["locked"]:
                return {"ok": False, "error": "NOT_AVAILABLE"}
            if veh["state"] != "Stored":
                return {"ok": False, "error": "NOT_STORED"}
            if now - player["last_spawn"] < SPAWN_COOLDOWN:
                return {"ok": False, "error": "COOLDOWN", "wait": SPAWN_COOLDOWN - (now - player["last_spawn"])}
            veh["state"] = "Out"
            player["last_spawn"] = now
            save_state(STATE)
            return {"ok": True, "vehicle": veh}

        if cmd == "STORE_CAR":
            plate = req.get("plate", "")
            veh = STATE["vehicles"].get(plate)
            if not veh or veh["owner"] != pid or veh["locked"]:
                return {"ok": False, "error": "NOT_AVAILABLE"}
            if veh["state"] == "Out":
                veh["state"] = "Stored"
                save_state(STATE)
            return {"ok": True, "vehicle": veh}

        if cmd == "MARK_IMPOUND":
            plate = req.get("plate", "")
            reason = req.get("reason", "destroyed")
            veh = STATE["vehicles"].get(plate)
            if not veh:
                return {"ok": False, "error": "UNKNOWN_PLATE"}
            wait = IMPOUND_POLICE_WAIT if reason == "police" else IMPOUND_DESTROY_WAIT
            veh["state"] = "Impound"
            veh["impound_ready"] = now + wait
            veh["locked"] = False
            save_state(STATE)
            return {"ok": True, "vehicle": veh}

        if cmd == "CLAIM_IMPOUND":
            plate = req.get("plate", "")
            veh = STATE["vehicles"].get(plate)
            if not veh or veh["owner"] != pid or veh["state"] != "Impound":
                return {"ok": False, "error": "NOT_IMPOUNDED"}
            if now < veh["impound_ready"]:
                return {"ok": False, "error": "WAIT", "wait": veh["impound_ready"] - now}
            fee = calc_impound_fee(veh["base_price"])
            if player["cash"] < fee:
                return {"ok": False, "error": "LOW_CASH", "fee": fee}
            player["cash"] -= fee
            veh["state"] = "Out"
            veh["impound_ready"] = 0
            save_state(STATE)
            return {"ok": True, "cash": player["cash"], "fee": fee, "vehicle": veh}

        if cmd == "QUICK_SELL":
            plate = req.get("plate", "")
            veh = STATE["vehicles"].get(plate)
            if not veh or veh["owner"] != pid or veh["locked"] or veh["state"] == "Impound":
                return {"ok": False, "error": "CANNOT_SELL"}
            payout = int(veh["base_price"] * QUICK_SELL_RATE)
            del STATE["vehicles"][plate]
            player["cash"] += payout
            save_state(STATE)
            return {"ok": True, "cash": player["cash"], "payout": payout}

        if cmd == "OFFER_TRADE":
            plate = req.get("plate", "")
            buyer_id = str(req.get("buyer_id", "")).strip()
            price = int(req.get("price", 0))
            veh = STATE["vehicles"].get(plate)
            if not veh or veh["owner"] != pid or veh["locked"] or veh["state"] == "Impound":
                return {"ok": False, "error": "CANNOT_TRADE"}
            if buyer_id not in STATE["players"] or buyer_id == pid:
                return {"ok": False, "error": "BAD_BUYER"}
            min_p = int(veh["base_price"] * TRADE_MIN_RATE)
            max_p = int(veh["base_price"] * TRADE_MAX_RATE)
            if price < min_p or price > max_p:
                return {"ok": False, "error": "PRICE_RANGE", "min": min_p, "max": max_p}
            veh["locked"] = True
            STATE["offers"][plate] = {"plate": plate, "seller": pid, "buyer": buyer_id, "price": price}
            save_state(STATE)
            return {"ok": True, "offer": STATE["offers"][plate]}

        if cmd == "ACCEPT_TRADE":
            plate = req.get("plate", "")
            offer = STATE["offers"].get(plate)
            if not offer or offer["buyer"] != pid:
                return {"ok": False, "error": "NO_OFFER"}
            seller = STATE["players"].get(offer["seller"])
            veh = STATE["vehicles"].get(plate)
            fee = int(offer["price"] * TRANSFER_FEE_RATE)
            total = offer["price"] + fee
            if not seller or not veh or player["cash"] < total:
                return {"ok": False, "error": "LOW_CASH", "total": total}
            player["cash"] -= total
            seller["cash"] += offer["price"]
            veh["owner"] = pid
            veh["locked"] = False
            del STATE["offers"][plate]
            save_state(STATE)
            return {"ok": True, "cash": player["cash"], "vehicle": veh, "fee": fee}

        if cmd == "CANCEL_TRADE":
            plate = req.get("plate", "")
            offer = STATE["offers"].get(plate)
            if offer and pid in (offer["seller"], offer["buyer"]):
                veh = STATE["vehicles"].get(plate)
                if veh:
                    veh["locked"] = False
                del STATE["offers"][plate]
                save_state(STATE)
            return {"ok": True}

    return {"ok": False, "error": "UNKNOWN_CMD"}


def client_thread(conn):
    with conn:
        buf = b""
        while True:
            chunk = conn.recv(4096)
            if not chunk:
                break
            buf += chunk
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                try:
                    req = json.loads(line.decode("utf-8"))
                    res = handle_request(req)
                except Exception as exc:
                    res = {"ok": False, "error": str(exc)}
                conn.sendall((json.dumps(res) + "\n").encode("utf-8"))


def main():
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
        s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        s.bind((HOST, PORT))
        s.listen(32)
        print(f"RealLifeRP server listening on {HOST}:{PORT}")
        while True:
            conn, _ = s.accept()
            threading.Thread(target=client_thread, args=(conn,), daemon=True).start()


if __name__ == "__main__":
    main()
