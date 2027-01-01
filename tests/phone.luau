local H, sent, heard = {}, {}, {}
local C = { native_id = 5 } function C:send_text(t, o) table.insert(sent, { t = t, o = o }) end function C:mark_read() sent.read = true end function C:hangup() end
local spec
package_phone = { contact = function(s) spec = s return C end }
local say = print print = function() error("print is not available in VISE Luau") end
vise = { log = function() end, events = { on = function(n, f) H[n] = f end, emit = function(n, p) table.insert(heard, n .. ":" .. tostring(p.id) .. ":" .. tostring(p.n)) end } }
require("home_invasions_phone")
local d = { subtitle = "s", no_calls = "nc", way = "W", other = "O", on_map = "M", items = {} }
local f = H["home_invasions:letters"] f(d) assert(#sent == 0 and heard[1] == "home_invasions:answer:here:0")
d.items = { { n = 1, text = "a", replies = 2, old = false } } f(d) f(d)
assert(#sent == 1 and sent[1].o.silent == false and #sent[1].o.replies == 2 and sent[1].o.replies[1].label == "W" and heard[3] == "home_invasions:answer:here:1")
spec.on_reply("way", C) assert(sent[2].t == "M" and #sent[2].o.replies == 2 and heard[4] == "home_invasions:answer:way:nil")
spec.on_reply("other", C) assert(heard[5] == "home_invasions:answer:other:nil" and #sent == 2)
d.items = { { n = 1, text = "a", replies = 2, old = true }, { n = 2, text = "b", replies = 0, old = true } } f(d) assert(#sent == 3 and sent[3].o.silent and #sent[3].o.replies == 0 and sent.read)
spec.on_call(C) assert(sent[4].t == "nc") f(nil) f({ items = 3 }) say("Handy-Skript: ok")
