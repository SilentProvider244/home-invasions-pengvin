// What the player reads, in German. tests in src/lib.rs look whether every text of the author's is here.
#pragma once
#include <cstring>
#include <string>

inline std::string inGerman(const char* text) {
    struct Pair { const char *english, *german; };
    static const Pair whole[] = {
        {"A guard dog!", "Ein Wachhund!"},
        {"A light blinks on the alarm box by the door: a silent alarm. Switch it off, or be quick.", "Am Alarmkasten neben der Tür blinkt ein Licht: stiller Alarm. Schalte ihn ab oder beeil dich."},
        {"The alarm box by the door is beeping. Switch it off, or be quick.", "Der Alarmkasten neben der Tür piept. Schalte ihn ab oder beeil dich."},
        {"Home Invasions: update VI Interiors to 0.7.1-win.11 or newer for the homes that only a snap gun opens.", "Home Invasions: Für Häuser, die nur mit der Dietrichpistole aufgehen, brauchst du ein neueres VI Interiors."},
        {"Home Invasions needs VI Interiors, and did not find it.", "Home Invasions braucht VI Interiors und hat es nicht gefunden."},
        {"Home Invasions needs a newer VI Interiors: 0.7.1-win.11 or later.", "Home Invasions braucht ein neueres VI Interiors."},
        {"Home Invasions found VI Interiors, but none of the homes it knows.", "Home Invasions hat VI Interiors gefunden, aber keines der Häuser, die es kennt."},
        {"Somebody downstairs is calling the police. Stop them.", "Unten ruft jemand die Polizei. Halte die Person auf."},
        {"Somebody in another room is calling the police. Stop them.", "In einem anderen Zimmer ruft jemand die Polizei. Halte die Person auf."},
        {"Somebody upstairs is calling the police. Stop them.", "Oben ruft jemand die Polizei. Halte die Person auf."},
        {"They are calling the police. Stop them.", "Da ruft jemand die Polizei. Halte die Person auf."},
        {"The alarm goes off.", "Der Alarm geht los."},
        {"The alarm is off, but the police already know.", "Der Alarm ist aus, aber die Polizei weiß schon Bescheid."},
        {"The alarm is off. Nobody was warned.", "Der Alarm ist aus. Niemand wurde gewarnt."},
        {"The dog does not trust you. Better leave.", "Der Hund traut dir nicht. Geh lieber."},
        {"The police know. Get out of there.", "Die Polizei weiß Bescheid. Verschwinde von dort."},
        {"That is not the code.", "Das ist nicht der Code."},
        {"The safe is open.", "Der Tresor ist offen."},
        {"They don't know you, and want you out of their home.", "Man kennt dich hier nicht und will, dass du gehst."},
        {"They give you the key of the safe.", "Du bekommst den Schlüssel zum Tresor."},
        {"You force the safe, and they can hear it. Whoever lives here has the key.", "Du brichst den Tresor auf, und das hört man. Wer hier wohnt, hat den Schlüssel."},
        {"You let go of the alarm box.", "Du lässt den Alarmkasten los."},
        {"You let go of the safe.", "Du lässt den Tresor los."},
        {"You open the safe.", "Du öffnest den Tresor."},
        {"You stopped the call.", "Du hast den Anruf verhindert."},
        {"You work on the alarm box. Walk away to let go.", "Du arbeitest am Alarmkasten. Geh weg, um aufzuhören."},
        {"SWITCH OFF ALARM", "ALARM ABSCHALTEN"},
        {"FORCE SAFE", "TRESOR AUFBRECHEN"},
        {"ENTER CODE", "CODE EINGEBEN"},
        {"OPEN SAFE", "TRESOR ÖFFNEN"},
    };
    for (const Pair& p : whole) if (!strcmp(p.english, text)) return p.german;
    // With the code in it.
    static const Pair before[] = {{"They tell you the code of the safe: ", "Du erfährst den Code des Tresors: "}, {"The code is ", "Der Code ist "}};
    static const Pair after[] = {{". Move to a digit, jump to press it, aim to leave.", ". Bewege dich zu einer Ziffer, drücke sie mit Springen, verlasse das Feld mit Zielen."}, {".", "."}};
    const std::string all = text;
    for (const Pair& b : before) if (!all.rfind(b.english, 0))
        for (const Pair& a : after) {
            const size_t from = strlen(b.english), end = strlen(a.english);
            if (all.size() >= from + end && !all.compare(all.size() - end, end, a.english)) return b.german + all.substr(from, all.size() - from - end) + a.german;
        }
    // What one notices at a door is put together from several of these.
    static const Pair parts[] = {
        {"No sound from inside.", "Von drinnen ist nichts zu hören."},
        {"It is quiet. Somebody is home, asleep by the sound of it.", "Es ist still. Jemand ist zu Hause und schläft offenbar."},
        {"More than one voice inside.", "Drinnen sind mehrere Stimmen."},
        {"Somebody is moving around inside.", "Drinnen bewegt sich jemand."},
        {"It has a silent alarm: the box is inside, by the door.", "Es gibt stillen Alarm: Der Kasten hängt innen neben der Tür."},
        {"It has an alarm: the box is inside, by the door.", "Es gibt eine Alarmanlage: Der Kasten hängt innen neben der Tür."},
        {"A dog growls behind the door.", "Hinter der Tür knurrt ein Hund."},
        {"There is a dog.", "Es gibt einen Hund."},
        {"This door won't give: it takes a snap gun.", "Diese Tür gibt nicht nach: Du brauchst eine Dietrichpistole."},
        {"You have been here not long ago.", "Du warst erst vor Kurzem hier."},
    };
    std::string out; size_t at = 0;
    while (at < all.size()) {
        const Pair* found = nullptr;
        for (const Pair& p : parts) if (!all.compare(at, strlen(p.english), p.english)) { found = &p; break; }
        if (!found) return all;                   // not one of those
        out += (out.empty() ? "" : " ") + std::string(found->german); at += strlen(found->english);
        while (at < all.size() && all[at] == ' ') ++at;
    }
    return out;
}
