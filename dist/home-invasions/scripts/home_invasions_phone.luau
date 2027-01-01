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

-- His face, a picture beside this script. The game can take it only some time after it has started.
local FACE = "home_invasions/marlow.png"
local face: string? = nil

local function tell(id: string, n: number?)
    pcall(vise.events.emit, "home_invasions:answer", { id = id, n = n })
end

-- With renew he is told to the phone once more, with everything that is known of him now.
local function contact(renew: boolean?): any
    if marlow == nil or renew then
        local first = marlow == nil
        marlow = Phone.contact({
            id = "home_invasions_marlow",
            name = "Marlow",
            avatar = face,
            subtitle = words.subtitle,
            callable = true,
            textable = true,
            on_call = function(c: any)
                pcall(function() c:hangup() end)
                c:send_text(words.no_calls, { delay_ms = 1500 })
            end,
            on_reply = function(id: string, c: any)
                if id == "way" then
                    tell("way") -- the mod draws the line on the map, and says with "home_invasions:way" what to answer
                elseif id == "other" then
                    tell("other")
                end
            end,
        })
        if first and marlow ~= nil then
            vise.log(LOG .. "Marlow is in the phone, contact " .. tostring(marlow.native_id))
        end
    end
    return marlow
end

-- { subtitle, no_calls, way, other, items = { { n, text, replies, old } } }: the oldest first, again and again.
pcall(vise.events.on, "home_invasions:letters", function(d: any)
    if type(d) ~= "table" or type(d.items) ~= "table" then
        return
    end
    for _, key in { "subtitle", "no_calls", "way", "other" } do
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

-- The name of the street at a place, as the game has it.
local function street(x: number, y: number, z: number): string?
    local main, cross, out = buffer.create(16), buffer.create(16), buffer.create(128)
    if not pcall(vise.native.call, "PATH::GET_STREET_NAME_AT_COORD", "v3,buf,buf->", x, y, z, main, cross) then
        return nil
    end
    local key = buffer.readu32(main, 0)
    if key == 0 or key == 0xFFFFFFFF then
        return nil
    end
    local fine, size = pcall(vise.native.call, "VISE::_GET_TEXT_LABEL", "u32,buf,i32->i32", key, out, 128)
    if not fine or type(size) ~= "number" or size < 3 or size > 42 then
        return nil
    end
    local name = buffer.readstring(out, 0, size)
    return if string.find(name, "%a") and not string.find(name, "[%c~|_<>{}]") and not string.find(name, "^0[xX]") and string.upper(name) ~= "NULL" then name else nil
end

-- { text } or { text, near, x, y, z }: near is the text with {street} in it. Answered in a tick, where the game can be asked.
local asked: any = nil
pcall(vise.events.on, "home_invasions:way", function(d: any)
    if type(d) == "table" and type(d.text) == "string" then
        asked = d
    end
end)
local face_tries, face_wait = 0, 0.0
local function look_for_face(dt: number)
    if face ~= nil or marlow == nil or face_tries >= 20 then
        return
    end
    face_wait -= dt
    if face_wait > 0 then
        return
    end
    face_tries, face_wait = face_tries + 1, 3.0
    local gui = (vise :: any).gameui
    if type(gui) ~= "table" or type(gui.picture_load) ~= "function" then
        face_tries = 20
        return
    end
    local fine, key = pcall(gui.picture_load, FACE, "home_invasions_marlow")
    if fine and type(key) == "string" then
        face = key
        contact(true)
        vise.log(LOG .. "Marlow has a face")
    elseif face_tries == 20 then
        vise.log(LOG .. "no face for Marlow: " .. tostring(key))
    end
end
vise.on_tick(function(dt: number)
    look_for_face(dt)
    local d = asked
    if d == nil then
        return
    end
    asked = nil
    local c = contact()
    if c == nil then
        return
    end
    local text, has_job = d.text, type(d.near) == "string" and type(d.x) == "number" and type(d.y) == "number" and type(d.z) == "number"
    if has_job then
        local name = street(d.x, d.y, d.z)
        if name ~= nil then
            text = string.gsub(d.near, "{street}", function()
                return name
            end)
        end
    end
    -- An answer takes the choices away: the way can be asked for again.
    c:send_text(text, { delay_ms = 800, replies = if has_job then answers else {} })
end)
