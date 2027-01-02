//! Compiles the author's code with the few changes that PengVIn needs. Each has to fit exactly once, so a newer version that differs is noticed here.

use std::path::PathBuf;
use std::{env, fs};

const CHANGES: &[(&str, &str)] = &[
    // PengVIn keeps the log.
    ("    if (!g_log) return;\n    SYSTEMTIME t; GetLocalTime(&t);\n    fprintf(g_log, \"[%02d:%02d:%02d] \", t.wHour, t.wMinute, t.wSecond);\n    va_list a; va_start(a, f); vfprintf(g_log, f, a); va_end(a);\n    fputc('\\n', g_log); fflush(g_log);\n",
     "    char line[1024]; va_list a; va_start(a, f); vsnprintf(line, sizeof line, f, a); va_end(a); hi_log(line);\n"),
    ("        g_log = _wfsopen((g_dir + L\"\\\\HomeInvasions.log\").c_str(), L\"w\", _SH_DENYNO);\n", ""),
    // A cast that only one compiler knows, and a file by its wide name.
    ("(long long(a.nFileSizeHigh) << 32)", "(static_cast<long long>(a.nFileSizeHigh) << 32)"),
    ("std::ifstream in(file.c_str(), std::ios::binary);", "std::ifstream in(hi_path(file.c_str()), std::ios::binary);"),
    // The settings are in PengVIn's menu: a change is taken while the game runs.
    ("if (g_set.debug) { static uint64_t next = 0; if (t > next)", "{ static uint64_t next = 0; if (t > next)"),
    // How much lies in a home is a setting here.
    ("#include \"rules.h\"\n", "#include \"rules.h\"\n#include \"loot.h\"\n#include \"glint.h\"\n#include \"errand.h\"\n#include \"marlow.h\"\n#include \"marks.h\"\n"),
    ("for (int item : rules::stock(v.k->home->kind, d)) {", "for (int item : loot::stock(v.k->home->kind, d, loot::Much(GetPrivateProfileIntW(L\"\", L\"loot\", 0, L\"\")))) {"),
    // It lies on the furniture, not above it.
    ("void stock(Visit& v) {\n", "void settle(Object& o, float on);\nvoid stock(Visit& v) {\n"),
    ("p.z + .05f, d.roll() * 6.28f)) logf(", "p.z + .05f, d.roll() * 6.28f)) settle(v.things.back().prop, p.z), logf("),
    // Who is in, people or a dog, is told at the door only on wish. The dog can be heard either way.
    ("    std::string t = !g_set.residents ? \"\"", "    const bool who = GetPrivateProfileIntW(L\"\", L\"who_is_home\", 0, L\"\") != 0;\n    std::string t = !who || !g_set.residents ? \"\""),
    ("if (exists(v.pet.r.ped) && !v.pet.dead) { t += v.pet.dog->is", "if (exists(v.pet.r.ped) && !v.pet.dead) { if (who) t += v.pet.dog->is"),
    // What lies there can be lit up: port/extras.h.
    ("void script() {\n    for (int tries", "#include \"extras.h\"\n\nvoid script() {\n    for (int tries"),
    ("        whoIsOut();\n        tick(seconds);\n    }\n}\n}  // namespace\n", "        whoIsOut();\n        tick(seconds);\n        errands();\n        keepGoal();\n        keepVillas();\n        seeLoot();\n    }\n}\n}  // namespace\n\nextern \"C\" void hi_frame() { drawFrame(); }\n"),
    // Loaded at the keypad: the camera and the player are as before. Loaded close by: what is missing now was not taken.
    ("            if (g_v) { for (Thing& o : g_v->things) remove(o.prop);", "            if (g_v) { padOff(*g_v); takeButton(*g_v); for (Thing& o : g_v->things) remove(o.prop);"),
    ("    for (Thing& t : v.things) if (settled && !t.taken && !exists(t.prop)) {\n", "    if (g_resumed && settled && now() - g_resumed < 20000) {\n        int lost = 0, there = 0; for (const Thing& t : v.things) if (!t.taken) ++(exists(t.prop) ? there : lost);\n        if (lost >= 2 && !there) { g_resumed = 0; logf(\"a save was loaded here\"); v.taken = 0; v.alarm.on = false; for (Thing& t : v.things) t.taken = true; return leave(); }\n    }\n    for (Thing& t : v.things) if (settled && !t.taken && !exists(t.prop)) {\n"),
    ("logf(\"a save was loaded\"); continue;", "logf(\"a save was loaded\"); remindErrand(); continue;"),
    ("        if (ENTITY::IS_ENTITY_DEAD(m)) { leave(); g_police = {}; continue; }\n", "        if (ENTITY::IS_ENTITY_DEAD(m)) { leave(); loseErrand(); g_police = {}; continue; }\n"),
];

/// Puts rows at the end of one of the author's lists.
fn append(text: &mut String, list: &str, rows: &str) {
    let start = text.find(&format!(" {list}[] = {{\n")).unwrap_or_else(|| panic!("the author's code is another now: {list}"));
    let end = start + text[start..].find("\n};").unwrap() + 1;
    text.insert_str(end, rows);
}

/// The author's headers as they are, and with the villas of `port/villas.txt` in the lists of homes, places, doors and rooms.
fn headers(root: &std::path::Path, out: &std::path::Path) {
    let read = |name: &str| fs::read_to_string(root.join("upstream").join(name)).unwrap().replace("\r\n", "\n");
    let count = |text: &str, list: &str| {
        let from = text.find(&format!(" {list}[] = {{\n")).unwrap();
        text[from..from + text[from..].find("\n};").unwrap()].lines().count() - 1
    };
    let [mut homes, mut places, mut rooms] = ["homes.h", "places.h", "rooms.h"].map(read);
    let (mut next_place, mut next_sign) = (count(&places, "kPlaces"), count(&rooms, "kSigns"));
    let mut rows: std::collections::BTreeMap<&str, String> = Default::default();
    let villas = fs::read_to_string(root.join("port/villas.txt")).unwrap();
    for villa in villas.split("\nhome ").skip(1) {
        let mut lines = villa.lines();
        let (name, size) = lines.next().unwrap().split_once(' ').unwrap();
        let mut counts = [0usize; 2];
        *rows.entry("kHomes").or_default() += &format!("    {{\"{name}\", Kind::Rich, {size}}},\n");
        for line in lines {
            let words: Vec<&str> = line.split(' ').collect();
            match words[..] {
                ["place", x, y, z, kind] => {
                    counts[0] += 1;
                    *rows.entry("kPlaces").or_default() += &format!("    {{{x}f, {y}f, {z}f, {kind}}},\n");
                }
                ["sign", x, y, z, good] => {
                    counts[1] += 1;
                    *rows.entry("kSigns").or_default() += &format!("    {{{x}f, {y}f, {z}f, {good}}},\n");
                }
                ["door", x, y, z] => *rows.entry("kDoors").or_default() += &format!("    {{\"{name}/17\", {x}f, {y}f, {z}f}},\n"),
                _ => panic!("port/villas.txt: {line}"),
            }
        }
        // As the author has the homes that were furnished anew: VI Interiors gives their ways out with the people.
        *rows.entry("kPlacesOf").or_default() += &format!("    {{\"{name}/17\", {next_place}, {}}},\n", counts[0]);
        *rows.entry("kSignsOf").or_default() += &format!("    {{\"{name}/17\", {next_sign}, {}}},\n", counts[1]);
        next_place += counts[0];
        next_sign += counts[1];
    }
    append(&mut homes, "kHomes", &rows["kHomes"]);
    // The author has every rich home locked, and for the snap gun only. A villa is locked like any other home, as the setting of VI Interiors says, and
    // can be broken into; or there would never be a job in one.
    homes += "inline bool isVilla(const Home& h) { const auto starts = [&h](const char* with) { const char* name = h.name; while (*with && *name == *with) ++name, ++with; return !*with; }; return starts(\"int_home_ds_\") || starts(\"int_home_fi_\"); }\n";
    for list in ["kPlaces", "kPlacesOf", "kDoors"] {
        append(&mut places, list, &rows[list]);
    }
    for list in ["kSigns", "kSignsOf"] {
        append(&mut rooms, list, &rows[list]);
    }
    for file in fs::read_dir(root.join("upstream")).unwrap().flatten().filter(|file| file.path().extension().is_some_and(|kind| kind == "h")) {
        fs::copy(file.path(), out.join(file.file_name())).unwrap();
    }
    let (from, to) = ("f.pickOnly = d.chance(r.pickOnly);", "f.pickOnly = d.chance(r.pickOnly) && !isVilla(h);");
    let rules = read("rules.h");
    assert_eq!(rules.matches(from).count(), 1, "the author's code is another now: {from}");
    for (name, text) in [("homes.h", homes), ("places.h", places), ("rooms.h", rooms), ("rules.h", rules.replacen(from, to, 1))] {
        fs::write(out.join(name), text).unwrap();
    }
}

fn main() {
    let root = PathBuf::from(env::var_os("CARGO_MANIFEST_DIR").unwrap());
    let out = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    for folder in ["port", "upstream"] {
        println!("cargo::rerun-if-changed={folder}");
    }
    let mut text = fs::read_to_string(root.join("upstream/homeinvasions.cpp")).unwrap().replace("\r\n", "\n");
    for (from, to) in CHANGES {
        assert_eq!(text.matches(from).count(), 1, "the author's code is another now: {from}");
        text = text.replacen(from, to, 1);
    }
    fs::write(out.join("homeinvasions.cpp"), text).unwrap();
    headers(&root, &out);
    cc::Build::new()
        .cpp(true)
        .std("c++20")
        .opt_level(2)
        .cargo_metadata(false)
        .include(root.join("port"))
        .include(&out)
        .flag("-fvisibility=hidden")
        .flag("-fno-gnu-unique")
        .flag("-fno-strict-aliasing")
        .flag("-maccumulate-outgoing-args")
        .flag("-Wno-unused-parameter")
        .flag("-Wno-missing-field-initializers")
        .flag("-Wno-misleading-indentation")
        .flag("-Wno-class-memaccess")
        .flag("-Wno-dangling-else")
        .flag("-Werror=return-type")
        .flag(format!("-ffile-prefix-map={}=.", root.display()))
        .flag(format!("-ffile-prefix-map={}=.", out.display()))
        .file(out.join("homeinvasions.cpp"))
        .file(root.join("port/platform.cpp"))
        .compile("home_invasions_cpp");
    // A libstdc++ for every processor, where that of the system is made for some only: see build.sh.
    println!("cargo::rerun-if-env-changed=STDCXX_DIR");
    if let Some(folder) = env::var_os("STDCXX_DIR") {
        println!("cargo::rustc-cdylib-link-arg=-L{}", folder.display());
    }
    for argument in ["-Wl,--whole-archive".to_owned(), out.join("libhome_invasions_cpp.a").display().to_string(), "-Wl,--no-whole-archive".into(), "-Wl,-Bstatic".into(), "-lstdc++".into(), "-Wl,-Bdynamic".into(), "-Wl,-z,defs".into()] {
        println!("cargo::rustc-cdylib-link-arg={argument}");
    }
}
