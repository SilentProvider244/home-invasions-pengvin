# Home Invasions for PengVIn (port)

A port of Home Invasions 0.6.0 by CrumbleCode. The rules, homes, people and sounds are theirs; the PengVIn port is by SilentProvider244.

Break into the homes of VI Interiors. Break the door open or use the snap gun, take the cash and jewels that lie around, open the safe and get out before the police are there. The people inside hide, run, shout, call the police or fight back, and some homes have a dog or an alarm.

## What you need

- **VI Interiors** is required: it makes the homes. After installing it, start the game once and load your save. It makes its buildings then, which needs about 560 MB, and may ask you to drive a few blocks away. When it says that it is done, close the game and start it again. Home Invasions works from that start on.
- **VISE** is needed for Marlow in the phone. Without it the break-in jobs are told on the screen, and all the rest works as well.
- **Break-in jobs are off at first.** Switch them on in Pause > Settings > PengVIn > Mods > Home Invasions > "Break-in jobs".

## What is in it

- At the keypad of a safe: move to a digit, jump to press it, aim or Backspace to leave.
- Loot (normal, more, a lot), police, residents, dogs, safes, alarms and the alarm's volume can be changed in Pause > Settings > PengVIn > Mods.
- **Glint on loot** (off, subtle, clear): a small light on what you can take, near you and on your floor. Not in the original, off at first.
- **The fourteen villas** that VI Interiors 0.7.1-win.19 and win.20 added have loot, alarms, safes and dogs too, as the rich homes of the original have them. They are locked as the setting of VI Interiors says. Jobs lead to those on the mainland. Each is a yellow house on the large map, never on the radar, as long as there is something to take; "Villas on the map" switches that off.
- **Break-in jobs** (not in the original): every now and then Marlow writes to your phone that somebody wants a laptop, a camera or a notebook out of a certain home. The home is a pink door on the big map, and on the radar when you are near; until you ask for the way, a column of pink light stands at its door. The line of the game's missions says what to do now. The thing lies there besides the usual loot and glows pink. That home is always locked, also if it is open otherwise. Bring it to the door that is marked then, on foot and without police behind you. Marlow waits there himself: he talks to you, takes the thing, pays you in cash, about $500 to $1,200, and goes. With the police behind you he runs, and if you attack him the job is off. Where he has no room to stand, or with "Meet Marlow in person" switched off, your money lies at the door. He speaks English, with subtitles in English or German; his voice has a volume of its own. Answer "Show me the way" to be led as in the game's missions: a pink line on the map and the radar, how far it is, and a pink arrow over the door ("Way to the job, as in missions" switches it off); or "Give me another one"; both are in the mod menu too. If your wallet has no room for the money, it goes to your bank account; if that is full too, you keep the thing until there is room. Who dies with the thing loses it. The contact needs the mod VISE; without it the jobs are told on the screen.
- **Tell me who is home** (off at first, on in the original): at the door a tip tells whether people or a dog are inside. Without it you find out yourself. Alarms and doors that only a snap gun opens are told either way.
- As in the original, the mod takes the doors of VI Interiors off the map. "Keep VI Interiors' doors on the map" leaves them there.
- Messages are in English, or in German when the game is.

## Source

https://github.com/SilentProvider244/home-invasions-pengvin. `upstream/` is the author's code unchanged, `port/` and `src/` stand in for Windows, `scripts/` has the contact for VISE's phone. Build with `./build.sh`.

License: MIT, see `LICENSE` and `NOTICE.md`. Not affiliated with or endorsed by Rockstar Games or Take-Two Interactive.
