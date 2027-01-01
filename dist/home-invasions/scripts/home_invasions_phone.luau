--!strict
-- Home Invasions for PengVIn, SilentProvider244, MIT.
-- Marlow in the phone: a contact of his own, and what he wrote can be read again in the messages. VISE keeps both apart
-- from the save of the game. The mod hands over what he wrote, this script puts it into the phone and hands back the answers.

local LOG = "[HomeInvasions] "
local found, lib = pcall(require, "phone_comms")
if not found or type(lib) ~= "table" then
    vise.log(LOG .. "this VISE has no contacts for the phone, the jobs are only shown on the screen")
    return
end
local Phone: any = lib

local marlow: any = nil
local seen = 0
local words: { [string]: string } = {}
local answers: { any } = {}

local function tell(id: string, n: number?)
    pcall(vise.events.emit, "home_invasions:answer", { id = id, n = n })
end

local function contact(): any
    if marlow == nil then
        marlow = Phone.contact({
            id = "home_invasions_marlow",
            name = "Marlow",
            subtitle = words.subtitle,
            callable = true,
            textable = true,
            on_call = function(c: any)
                pcall(function() c:hangup() end)
                c:send_text(words.no_calls, { delay_ms = 1500 })
            end,
            on_reply = function(id: string, c: any)
                if id == "way" then
                    tell("way")
                    -- An answer takes the choices away: the way can be asked for again.
                    c:send_text(words.on_map, { delay_ms = 1200, replies = answers })
                elseif id == "other" then
                    tell("other")
                end
            end,
        })
        if marlow ~= nil then
            vise.log(LOG .. "Marlow is in the phone, contact " .. tostring(marlow.native_id))
        end
    end
    return marlow
end

-- { subtitle, no_calls, way, other, on_map, items = { { n, text, replies, old } } }: the oldest first, again and again.
pcall(vise.events.on, "home_invasions:letters", function(d: any)
    if type(d) ~= "table" or type(d.items) ~= "table" then
        return
    end
    for _, key in { "subtitle", "no_calls", "way", "other", "on_map" } do
        words[key] = if type(d[key]) == "string" then d[key] else ""
    end
    local new, read = 0, true
    for _, item in d.items do
        if type(item) == "table" and type(item.n) == "number" and type(item.text) == "string" and item.n > seen then
            local c = contact()
            if c == nil then
                return -- no room in the phone: the mod goes on with the screen
            end
            seen = item.n
            new += 1
            read = read and item.old == true
            answers = {}
            if type(item.replies) == "number" and item.replies >= 1 then
                table.insert(answers, { id = "way", label = words.way })
            end
            if type(item.replies) == "number" and item.replies >= 2 then
                table.insert(answers, { id = "other", label = words.other })
            end
            c:send_text(item.text, { silent = item.old == true, replies = answers })
        end
    end
    if new > 0 and read then
        marlow:mark_read()
    end
    tell("here", seen)
end)
