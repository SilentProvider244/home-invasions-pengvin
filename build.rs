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
    ("#include \"rules.h\"\n", "#include \"rules.h\"\n#include \"loot.h\"\n#include \"glint.h\"\n#include \"errand.h\"\n#include \"marks.h\"\n"),
    ("for (int item : rules::stock(v.k->home->kind, d)) {", "for (int item : loot::stock(v.k->home->kind, d, loot::Much(GetPrivateProfileIntW(L\"\", L\"loot\", 0, L\"\")))) {"),
    // It lies on the furniture, not above it.
    ("void stock(Visit& v) {\n", "void settle(Object& o, float on);\nvoid stock(Visit& v) {\n"),
    ("p.z + .05f, d.roll() * 6.28f)) logf(", "p.z + .05f, d.roll() * 6.28f)) settle(v.things.back().prop, p.z), logf("),
    // Who is in, people or a dog, is told at the door only on wish. The dog can be heard either way.
    ("    std::string t = !g_set.residents ? \"\"", "    const bool who = GetPrivateProfileIntW(L\"\", L\"who_is_home\", 0, L\"\") != 0;\n    std::string t = !who || !g_set.residents ? \"\""),
    ("if (exists(v.pet.r.ped) && !v.pet.dead) { t += v.pet.dog->is", "if (exists(v.pet.r.ped) && !v.pet.dead) { if (who) t += v.pet.dog->is"),
    // What lies there can be lit up: port/extras.h.
    ("void script() {\n    for (int tries", "#include \"extras.h\"\n\nvoid script() {\n    for (int tries"),
    ("        whoIsOut();\n        tick(seconds);\n    }\n}\n}  // namespace\n", "        whoIsOut();\n        tick(seconds);\n        errands();\n        seeLoot();\n    }\n}\n}  // namespace\n\nextern \"C\" void hi_frame() { drawFrame(); }\n"),
    ("logf(\"a save was loaded\"); continue;", "logf(\"a save was loaded\"); remindErrand(); continue;"),
    ("        if (ENTITY::IS_ENTITY_DEAD(m)) { leave(); g_police = {}; continue; }\n", "        if (ENTITY::IS_ENTITY_DEAD(m)) { leave(); loseErrand(); g_police = {}; continue; }\n"),
];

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
    cc::Build::new()
        .cpp(true)
        .std("c++20")
        .opt_level(2)
        .cargo_metadata(false)
        .include(root.join("port"))
        .include(root.join("upstream"))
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
