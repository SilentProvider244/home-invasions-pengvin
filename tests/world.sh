#!/bin/bash
# Builds the script as the mod has it, with a small world instead of the game, and plays several jobs in it. Then the tip at a door.
set -e
cd "$(dirname "$(readlink -f "$0")")/.."
made=$(ls -t target/release/build/home-invasions*/*/out/homeinvasions.cpp target/release/build/home-invasions*/out/homeinvasions.cpp 2>/dev/null | head -1)
out=$(mktemp -d)
hashes=()
for name in PLAYER_PED_ID GET_ENTITY_COORDS GET_ENTITY_MODEL SET_ENTITY_COORDS_NO_OFFSET DOES_ENTITY_EXIST IS_ENTITY_DEAD START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE GET_PLAYER_WANTED_LEVEL DRAW_LIGHT_WITH_RANGE IS_PED_IN_ANY_VEHICLE GET_CLOCK_HOURS GET_CLOCK_YEAR GET_CLOCK_DAY_OF_MONTH IS_PED_USING_SCENARIO_HASH TASK_BARK; do
    hash=$(grep -oE " $name\(.*invoke<[A-Za-z0-9]+>\(0x[0-9A-Fa-f]+ull" upstream/natives.h | head -1 | grep -oE '0x[0-9A-Fa-f]+ull$')
    hashes+=("-DHASH_$name=$hash")
done
g++ -std=c++20 -g -w -fno-strict-aliasing -fsanitize=address,undefined -fno-sanitize=alignment -Iport -I"$(dirname "$made")" "${hashes[@]}" "$PWD/$made" tests/world.cpp -o "$out/world" -lpthread
for round in 1 2 3 4 5; do mkdir "$out/$round"; echo "seed $((round * 7919))" > "$out/$round/HomeInvasions.sav"; "$out/world" "$out/$round"; done | sort | uniq -c
for round in 1 2 3 4 5; do mkdir "$out/p$round"; echo "seed $((round * 7919))" > "$out/p$round/HomeInvasions.sav"; PHONE=1 "$out/world" "$out/p$round"; done | grep -v "not in this" | sort | uniq -c
for with in "" 1; do mkdir "$out/r$with"; echo "1 1 int_home_ss_27_house_03a int_home_ss_22_blue_pitched_house 0.0" > "$out/r$with/HomeInvasions.job"; RESUME=1 ${with:+env PHONE=1} "$out/world" "$out/r$with"; done
for with in "PHONE=1 BANK=1" "PHONE=1 BANK=2" "BANK=2"; do folder=$out/b${with//[ =]/}; mkdir "$folder"; echo "2 0 int_home_ss_27_house_03a int_home_ss_22_blue_pitched_house 0.0" > "$folder/HomeInvasions.job"; env $with "$out/world" "$folder"; done
for how in 1 2 3 4 5 6 7 8; do for with in "" "PHONE=1"; do [ "$how$with" = 6 ] || [ "$how$with" = 7 ] && continue; folder=$out/m$how${with%=1}; mkdir "$folder"; echo "2 0 int_home_ss_27_house_03a int_home_ss_22_blue_pitched_house 0.0" > "$folder/HomeInvasions.job"; env MAN=$how $with "$out/world" "$folder"; done; done | grep -v "not in this"
mkdir "$out/l"; echo "seed 5" > "$out/l/HomeInvasions.sav"; LOAD=1 "$out/world" "$out/l"
mkdir "$out/t"; echo "seed 5" > "$out/t/HomeInvasions.sav"; TEST_JOB="int_home_ss_20_house_07 int_home_ss_22_blue_pitched_house" "$out/world" "$out/t" | head -1
# With INTERIORS, the folder of VI Interiors, a job in every villa of port/villas.txt, and back to the one before.
if [ -d "$INTERIORS" ]; then last=$(grep ^home port/villas.txt | tail -1 | cut -d' ' -f2); for home in $(grep ^home port/villas.txt | cut -d' ' -f2); do mkdir "$out/v$home"; echo "seed 5" > "$out/v$home/HomeInvasions.sav"; FILES=$INTERIORS TEST_JOB="$home $last" "$out/world" "$out/v$home" | head -1 | sed "s/^/$home: /"; last=$home; done; fi
g++ -std=c++20 -g -w -fno-strict-aliasing -fsanitize=address,undefined -fno-sanitize=alignment -Iport -I"$(dirname "$made")" "${hashes[@]}" "-DMADE=\"$PWD/$made\"" -c tests/door.cpp -o "$out/door.o"
g++ -std=c++20 -g -w -fno-strict-aliasing -fsanitize=address,undefined -fno-sanitize=alignment -Iport -I"$(dirname "$made")" port/platform.cpp "$out/door.o" -o "$out/door" -lpthread
ASAN_OPTIONS=detect_leaks=0 "$out/door"
