local say = print print = function() error("print is not available in VISE Luau") end
local H, sent, heard, tick, street, label = {}, {}, {}, nil, 77, "Ocean Drive"
local C = { native_id = 5 } function C:send_text(t, o) assert(type(t) == "string" and #t <= 240) table.insert(sent, { t = t, o = o }) end function C:mark_read() sent.read = true end function C:hangup() end
local spec O, B = nil, { room = 5000, has = 100, booked = 0, purse = 50 }
package_phone = { contact = function(s) spec = s return C end }
vise = { log = function() end, on_tick = function(f) tick = f end, events = { on = function(n, f) H[n] = f end, emit = function(n, p) table.insert(heard, n .. ":" .. tostring(p.id) .. ":" .. tostring(p.n)) end },
    native = { call = function(n, sig, ...) local a = { ... }
        if n == "PATH::GET_STREET_NAME_AT_COORD" then if street == nil then error("no") end assert(sig == "v3,buf,buf->" and a[1] == 1 and a[3] == 3) buffer.writeu32(a[4], 0, street) return nil end
        if n == "VISE::_IS_MISSION_ACTIVE" then return O ~= nil and O.mission == true elseif n == "ANIMSCENE::_IS_CUTSCENE_PLAYING" or n == "CAMERA::IS_SCREEN_FADED_OUT" then return false
        elseif n == "VISE::_SHOW_OBJECTIVE" then if O.fail then return 0 end O.n = (O.n or 0) + 1 local t = buffer.tostring(a[1]) table.insert(O.log, "+" .. string.sub(t, 1, #t - 1)) return O.n elseif n == "VISE::_CLEAR_OBJECTIVE" then table.insert(O.log, "-" .. a[1]) return true end
        if n == "VISE::_ADD_CASH" then assert(sig == "u32,i64->i64" and a[1] == 0x96F2DE61) if a[2] ~= 0 then B.cashed = (B.cashed or 0) + 1 if B.none then return -1 end B.purse += a[2] end return B.purse end
        if n == "VISE::_SHOW_SUBTITLE" then assert(a[2] >= 800) B.sub = buffer.tostring(a[1]) return 3 end
        if n == "VISE::_BANK_ROOM" then return B.room elseif n == "VISE::_GET_BANK_BALANCE" then assert(a[1] == 0) return B.has elseif n == "VISE::_BANK_CREDIT" then B.booked += 1 if B.late then B.due = a[1] elseif B.none then return 0 else B.has += a[1] end return a[1] end
        assert(n == "VISE::_GET_TEXT_LABEL" and a[1] == 77 and a[3] == 128) buffer.writestring(a[2], 0, label) return #label end } }
local asks_, ready = 0, false vise.gameui = { picture_load = function(p, k) asks_ += 1 assert(p == "home_invasions/marlow.png" and k == "home_invasions_marlow") if ready then return "0xAB12" end return nil, "not yet" end }
require("home_invasions_phone")
local d = { subtitle = "s", no_calls = "nc", way = "W", other = "O", items = {} }
local f = H["home_invasions:letters"] f(d) assert(#sent == 0 and heard[1] == "home_invasions:answer:here:0")
d.items = { { n = 1, text = "a", replies = 2, old = false } } f(d) f(d)
assert(#sent == 1 and sent[1].o.silent == false and #sent[1].o.replies == 2 and sent[1].o.replies[1].label == "W" and heard[3] == "home_invasions:answer:here:1")
-- Nach dem Weg gefragt: erst die Mod, dann die Antwort mit Strasse, und beide Antworten bleiben da.
spec.on_reply("way", C) assert(#sent == 1 and heard[4] == "home_invasions:answer:way:nil")
local w = H["home_invasions:way"] local function told(x) w(x) assert(#sent == told_before) tick(0.1) told_before = #sent tick(0.1) assert(#sent == told_before) return sent[#sent] end
told_before = #sent
local full = { text = "far", near = "far, near {street}.", x = 1, y = 2, z = 3 }
local s = told(full) assert(s.t == "far, near Ocean Drive." and #s.o.replies == 2)
label = "100% Way" assert(told(full).t == "far, near 100% Way.") -- ein % im Namen darf die Ersetzung nicht stoeren
for _, bad in { "NULL", "0x12AB", "~s~Road", "--", "a" } do label = bad assert(told(full).t == "far", bad) end
label = "Ocean Drive" for _, key in { 0, 4294967295, false } do street = key or nil assert(told(full).t == "far") end street = 77
s = told({ text = "none" }) assert(s.t == "none" and #s.o.replies == 0)
w(nil) w({ text = 5 }) tick(0.1) assert(#sent == told_before)
local n = #sent spec.on_reply("other", C) assert(heard[5] == "home_invasions:answer:other:nil" and #sent == n)
d.items = { { n = 1, text = "a", replies = 2, old = true }, { n = 2, text = "b", replies = 0, old = true } } f(d) assert(#sent == n + 1 and sent[n + 1].o.silent and #sent[n + 1].o.replies == 0 and sent.read)
-- Das Gesicht: erst nicht bereit, dann da; der Kontakt bleibt derselbe und behaelt alles.
for _ = 1, 40 do tick(0.1) end assert(asks_ >= 2 and asks_ < 6 and spec.avatar == nil) local was = asks_ ready = true for _ = 1, 40 do tick(0.1) end
assert(asks_ == was + 1 and spec.avatar == "0xAB12" and spec.on_reply and spec.on_call and spec.id == "home_invasions_marlow") for _ = 1, 80 do tick(0.1) end assert(asks_ == was + 1)
-- Lohn aufs Konto: genau einmal, erst gemeldet, wenn er da ist.
local P = H["home_invasions:pay"] local function pays(x) heard = {} P(x) P(x) for _ = 1, 70 do tick(0.1) if B.due and _ == 9 then B.has += B.due B.due = nil end end assert(#heard == 1) return heard[1] end
assert(pays({ n = 11, amount = 836 }) == "home_invasions:answer:paid:11" and B.has == 936 and B.booked == 1) P({ n = 11, amount = 836 }) tick(0.1) assert(B.booked == 1)
B.late = true assert(pays({ n = 12, amount = 500 }) == "home_invasions:answer:paid:12" and B.has == 1436 and B.booked == 2) B.late = nil
B.room = 499 assert(pays({ n = 13, amount = 500 }) == "home_invasions:answer:refused:13" and B.booked == 2) B.room = -1 assert(pays({ n = 14, amount = 5 }) == "home_invasions:answer:refused:14" and B.booked == 2)
B.room = 5000 B.none = true assert(pays({ n = 15, amount = 500 }) == "home_invasions:answer:refused:15" and B.has == 1436)
P(nil) P({ n = 16 }) P({ n = 16, amount = 0 }) tick(0.1) assert(B.booked == 3)
-- Lohn bar: genau einmal ins Portemonnaie, das Konto bleibt; und was Marlow sagt.
B.none = nil assert(pays({ n = 21, amount = 640, cash = true }) == "home_invasions:answer:paid:21" and B.purse == 690 and B.cashed == 1 and B.booked == 3 and B.has == 1436)
B.none = true assert(pays({ n = 22, amount = 640, cash = true }) == "home_invasions:answer:refused:22" and B.purse == 690) B.none = nil
local S = H["home_invasions:subtitle"] S({ text = "Marlow: Zeig her.", ms = 100 }) assert(B.sub == "Marlow: Zeig her.\0") S(nil) S({ text = 4, ms = 5 }) S({ text = "x" }) assert(B.sub == "Marlow: Zeig her.\0")
-- Zieltext: erscheint beim Wechsel, schweigt in Missionen, kommt danach wieder; ein fremder Text bleibt.
local G = H["home_invasions:goal"] O = { log = {} } local function later() for _ = 1, 8 do tick(0.1) end end
G({ text = "Finde die Kamera." }) later() assert(#O.log == 1 and O.log[1] == "+Finde die Kamera.") later() assert(#O.log == 1)
O.mission = true heard = {} later() later() assert(#heard == 1 and heard[1] == "home_invasions:answer:mission:1") assert(#O.log == 2 and O.log[2] == "-1") G({ text = "Heb dein Geld auf." }) later() assert(#O.log == 2) O.mission = false heard = {} later() assert(#heard == 1 and heard[1] == "home_invasions:answer:mission:0") assert(O.log[3] == "+Heb dein Geld auf.")
G({ text = "" }) later() assert(O.log[4] == "-2" and #O.log == 4) G({ text = 5 }) G(nil) later() assert(#O.log == 4)
O.fail = true G({ text = "x" }) later() assert(#O.log == 4) for _ = 1, 400 do tick(0.1) end O.fail = false for _ = 1, 210 do tick(0.1) end assert(O.log[5] == "+x" and #O.log == 5)
spec.on_call(C) assert(sent[n + 2].t == "nc") f(nil) f({ items = 3 }) say("Handy-Skript: ok")
