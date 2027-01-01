local say = print print = function() error("print is not available in VISE Luau") end
local H, sent, heard, tick, street, label = {}, {}, {}, nil, 77, "Ocean Drive"
local C = { native_id = 5 } function C:send_text(t, o) assert(type(t) == "string" and #t <= 240) table.insert(sent, { t = t, o = o }) end function C:mark_read() sent.read = true end function C:hangup() end
local spec
package_phone = { contact = function(s) spec = s return C end }
vise = { log = function() end, on_tick = function(f) tick = f end, events = { on = function(n, f) H[n] = f end, emit = function(n, p) table.insert(heard, n .. ":" .. tostring(p.id) .. ":" .. tostring(p.n)) end },
    native = { call = function(n, sig, ...) local a = { ... }
        if n == "PATH::GET_STREET_NAME_AT_COORD" then if street == nil then error("no") end assert(sig == "v3,buf,buf->" and a[1] == 1 and a[3] == 3) buffer.writeu32(a[4], 0, street) return nil end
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
spec.on_call(C) assert(sent[n + 2].t == "nc") f(nil) f({ items = 3 }) say("Handy-Skript: ok")
