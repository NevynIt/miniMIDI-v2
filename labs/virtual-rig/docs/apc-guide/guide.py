"""Build the musician's guide. All input, styles and fonts live in this checkout."""
from base64 import b64encode
from html import escape as esc
from pathlib import Path

here = Path(__file__).resolve().parent
lab = here.parents[1]
output = lab / "build" / "apc-guide"
output.mkdir(parents=True, exist_ok=True)
base = "https://ai.dweomyr.it/minimidi"
apps = {
    "Chooser": "/apc-emulator/map.html?build=r68-2",
    "Night 8": "/apc-emulator/set.html",
    "Pad slots": "/apc-emulator/set.html?slots=on&oled=off#files",
    "Surfaces": "/apc-emulator/surfaces.html",
    "Virtual Rig": "/virtual-rig/apc.html",
}
chapters = {"C": "Chooser", "N": "Night 8", "S": "Surfaces", "V": "Virtual Rig",
            "F": "Files", "G": "Getting started", "R": "Design review"}
pages = []
cols = "ABCDEFGH"
empty = ["–"] * 8
right = ["Clip stop", "Solo", "Mute", "Rec arm", "Select"]
legacy = ["Patchbay", "Steps or|Lanes", "Patterns", "Mixer", "Sends"]
choosetracks = ["Track " + str(i) for i in range(1, 9)]
stock = "Bass Pluck Reed Pad Kit Echo Room Main".split()
players = "01 02 03 04 05 X Y Main".split()
night = "Split Lower Upper Pads Band Kit Ember Main".split()
track_names = "Bass Chime Chord Kick Clap Hats Rim Lead".split()
rig_names = "Kick Clap Hats Rim Bass Pluck Pad Lead".split()
picker = "Patchbay Steps Lanes Patterns Mixer Sends Drums Files Voice Space".split()
links = {s.lower(): "c-" + s.lower() for s in picker}
links["files"] = "slots"

def jump(key, title):
    return f'<a class="jump" href="#{key}">{title}</a>'

def table(head, rows):
    def row(kind, data):
        return "<tr>" + "".join(f"<{kind}>{v}</{kind}>" for v in data) + "</tr>"
    return "<table><thead>" + row("th", head) + "</thead><tbody>" + "".join(
        row("td", values) for values in rows) + "</tbody></table>"

def add(key, section, title, lead, content, tryit, marker="", kind="", cue="Try"):
    assert not any(p[0] == key for p in pages), key
    pages.append((key, section, title, lead, content, tryit, marker, kind, cue))

def notes(items):
    return '<aside class="notes">' + "".join(
        '<section class="note' + (' warn' if heading.startswith("!") else '') +
        '"><h3>' + heading.lstrip("!") + '</h3>' + body + '</section>'
        for heading, body in items) + '</aside>'

def color(items, code):
    return [(x, code) for x in items]

def pad(label, kind="pad"):
    text, tint = label if isinstance(label, tuple) else (label, "")
    if text in ("–", "", "—"):
        tint = "off"
        text = "–"
    return f'<div class="{kind} {tint}">' + esc(text).replace("|", "<br>") + '</div>'

def axis(label):
    return f'<span class="axis">{label}</span>'

def caption(kind, i, name):
    return f'<div class="{kind}"><b>{kind[0].upper()}{i+1}</b>{esc(name)}</div>'

def diagram(rows, side, tracks, knobs, lower, stop="Stop"):
    assert len(rows) == len(side) == 5 and len(tracks) == len(knobs) == 8
    dom = '<figure class="diagram"><div class="grid">' + axis("") + "".join(map(axis,cols)) + axis("RIGHT")
    for j,row in enumerate(rows):
        assert len(row) == 8, row
        dom += axis(j+1) + "".join(pad(item) for item in row) + pad(side[j],"side")
    dom += axis("") + "".join(caption("track",i,n) for i,n in enumerate(tracks)) + pad(stop, "side")
    dom += '</div><div class="grid knobs">' + axis("") + "".join(
        caption("knob",i,n) for i,n in enumerate(knobs)) + axis("KNOBS") + "</div>"
    return dom + '<figcaption class="line">' + lower + "</figcaption></figure>"

def panel(key, section, title, lead, rows, info, tryit, *, side=None, tracks=None, knobs=None,
          lower=None, marker="", stop="Stop", kind=""):
    if side is None:
        side = {"C": right, "S": legacy, "V": legacy}.get(section, ["–"]*5)
    if tracks is None:
        tracks = choosetracks if section == "C" else empty
    if knobs is None:
        knobs = {"N":night,"V":players}.get(section,stock)
    if lower is None:
        lower = {
            "C": "Right buttons choose what T1–T8 do. Shift + T3 goes back. Shift + T4 goes forward. " + jump("c-controls","See all shifted controls.") + " K8 stays on Main.",
            "N": "Shift + Select opens the chooser. Shift + T3 goes back. Shift + T4 goes forward. Plain track and right buttons have no page action here.",
            "S": "Right buttons change page. Shift + the second swaps Steps and Lanes. Shift + T8 opens Files. " + jump("legacy","See transport and shortcuts."),
            "V": "Right buttons change page. Shift + the second swaps Steps and Lanes. Open Sequencer for edits. " + jump("legacy","See transport and shortcuts."),
        }[section]
    add(key,section,title,lead,'<div class="main">'+diagram(rows,side,tracks,knobs,lower,stop)+
        notes(info)+'</div>',tryit,marker,kind)

add("index","G","APC Key 25 mk2", "", "", "Start with A5 in Pad slots. Turn off Labels and OLED, then try the same save by position alone.",kind="toc")
add("orientation","G","Read the controller", "The same address always means the same physical pad. The page determines its job.",
    '<div class="main">'+diagram([
        [(f"{c}{i}|{(5-i)*8+j}","a hi" if (c,i)==("A",5) else ("m" if j%2==0 else "s"))
         for j,c in enumerate(cols)] for i in range(1,6)],right,
        ["▲","▼","◀","▶","Volume","Pan","Send","Device"],["1","2","3","4","5","6","7","8"],
        "Each pad shows its address above its MIDI note. T1–T8 are the small buttons below the grid. The knobs are drawn in a line here. On the controller, K1–4 sit above K5–8.", "Stop all|clips")+
    notes([
        ("Find A5", "Columns run A to H from the left. Rows run 1 to 5 from the top. A5 is bottom left, MIDI pad 0. H1 is top right, pad 39. The separate right buttons sit outside the grid."),
        ("Read a diagram", "Each colored square names an action or a value. A dash means no action in this view. The tints group related actions. Only the written light descriptions specify the actual LEDs."),
        ("Find your version", "Use the page title in the browser. The chooser and Night 8 use Shift + Select. Surfaces and Virtual Rig use the right column for navigation. The diagrams show each layout as it works today.")
    ])+'</div>',
    "Find A1, H1, H5 and A5 clockwise. The next two controls to the right of H5 are Select and the knob section.", "Physical layout")
add("keys","G","Keys, gestures and transport", "Focus the controller before using the computer keyboard. Keep sound off if you only want to inspect lights.",
    table(["Control","What it does","Watch for"],[
        ("25 piano keys","Play C3–C5 at the starting octave. The computer keys <b>ZSXDCVGBHNJM</b> play the first 12 notes, <b>Q2W3ER5T6Y7UI</b> the next 13.","Q is middle C, M is B3 and U is B4. A piano B4 and T8 both use number 71 on separate MIDI cables."),
        ("Oct − / Oct +","Step down or up by an octave. The computer shortcuts are [ and ]. Press both octave controls together to reset.","The emulator ranges from four octaves down to five up. Keys above MIDI 127 are unavailable."),
        ("Sustain","Hold to sustain, then release to lift. A browser Hold Sustain button latches this gesture where offered.","Keep the chooser on Shift + Select if you use the pedal. The chooser’s optional A setting shares it."),
        ("Shift","Hold while pressing another button. Release both before choosing a destination. To work with one pointer, use the browser’s shortcut button.","Shift changes some pad and knob functions. The current effect depends on the page and version."),
        ("Knobs and focus","Drag up or down. With a knob focused, use the arrow keys. Tab moves between controls. Arrows move through the pad grid.","Space or Enter activates a focused button. Computer Escape releases held controls. The red ESC pad in Files changes the file editor."),
        ("Play / Stop / Record","The triangle and bars are Play. The square below the right column is Stop All Clips. The dot is Record.","Choose the transport sheet for your layout. "+jump("c-controls","Chooser")+" · "+jump("n-controls","Night 8")+" · "+jump("legacy","Surfaces and Rig")+" · "+jump("v-play","Rig Play")),
    ]),"Hold a piano note, change page and release it. In Steps, a held step can capture the piano key for editing.", "Shared device")

add("proposal","R","One way to drive the rig", "Proposed common controls for review. These choices would change several existing layouts.",
    table(["Gesture","Recommended behavior","Why it matters"],[
        ("Shift + Select","Open one chooser. Release both, then release a lit pad to enter. Repeat to cancel. Keep the existing ten addresses.","A limited set lights only its available pages. Keep the other positions empty so Files is always H1."),
        ("Right buttons","Pick Clip Stop, Solo, Mute, Rec Arm or Select. A plain T1–T8 then acts on that track. Files temporarily owns T1–T8.","A track button should not unexpectedly launch an entire scene. Put scene launches on row 5 of Patterns."),
        ("Shift + T1–T4","Use T1 and T2 for previous and next bank or track. Use T3 for Back and T4 for Next.","The same movement works on Patchbay and Lanes. Keep a way back after following a shortcut."),
        ("Shift + T5–T8","Choose Level, Pan, Send or Device. Keep K8 on Main everywhere. Give tempo its own labeled control in the transport.","The current Rig puts tempo on K8 in two pages. A level adjustment can unexpectedly change the beat."),
        ("Play / Record","Play pauses and continues. Stop rewinds and disarms. Record arms or closes a pass. Shift + Record selects Play or First note.","Move Undo behind a deliberate review. Keep Shift + Stop for Panic and Shift + Play to resume input."),
        ("H1 · Files","Choose a coordinate. Tap one lit action, then tap it again to confirm. T8 cancels. Put named sets behind T6.","The OLED adds names and detail. Normal saving, replacing, loading and setting startup can work by position alone."),
    ]),"Compare the current conflicts on the last sheet before adopting the proposal. Existing music controls are unchanged.",
    "Proposal","proposal","Review")

coords = [[(c+str(r), "a hi" if (c,r)==("A",5) else "m" if (c,r)==("H",5) else
            "v" if (c,r)==("D",2) else "g") for c in cols] for r in range(1,6)]
panel("slots","F","Files   /   Pad slots", "A pad is the address and the filename. A5 is the first column, fifth row. No alphabet entry or scrolling is needed.",
    coords,[
        ("Start at H1", "In the chooser or Night 8, press Shift + Select and choose H1. In Surfaces, press Shift + T8. From the directory, T6 switches between Pad slots and Names. Cancel a draft first."),
        ("Choose once", "Tap a pad or turn K1. Yellow selects. Unlit pads are empty, green holds a set, violet marks startup. The example has D2 at startup, H5 saved and A5 selected. Red means blocked."),
        ("Confirm deliberately", "Only lit actions apply. Tap once to preview. The pad pulses and the matching track button blinks. Release, then tap the same button again. T8 cancels a preview or clears the selection.")
    ],"Stop. Select empty A5, tap T1 twice, then T8. A5 should be green. Select it again and tap T2 once, then T8 to cancel.",
    tracks=["Save","Replace","Boot","Load *","–","Names","–","Cancel"],knobs=["Browse"]+["·"]*6+["Main"],
    lower="* T4 loads only in Night 8. K2–7 and the right buttons retain the host page’s behavior. Use unshifted tracks for file actions. T5 is reserved for names.",
    marker="Browser prototype")
add("actions","F","Files   /   Read the lights", "One bank offers 40 addresses. Each demo can hold up to 12 entries in total, including the sets it starts with.",
    table(["Button","What you do in Pad slots","What changes"],[
        ("T1 · Save","Select an empty pad. Tap T1. Green pulses. Tap the blinking T1 again.","A new entry uses the coordinate as its name. After saving, T8 clears yellow to reveal the green pad."),
        ("T2 · Replace","Select a saved pad. Tap T2. Amber pulses. Tap T2 again to overwrite only that slot.","The entry keeps its identity. If you have doubts, cancel with T8 or choose an empty slot instead."),
        ("T3 · Boot","Choose a saved pad. Tap T3 for violet. Confirm with a second T3.","Sets the next startup choice. T8 clears the selection and reveals violet. The open set stays in place."),
        ("T4 · Load","Night 8 only. Stop, release the keys and lift Sustain. Choose a saved pad, tap T4 for blue, then T4 again.","Unsaved changes are discarded on recall. The loaded set stays stopped. Check the mix and split before pressing Play."),
        ("T5–T8","T5 and T7 are unused here. T6 switches to Names while browsing. T8 cancels a preview, then clears selection.","A different pad or wrong confirmation button cannot accept a pending action. Only a fresh press and release of the blinking button can."),
        ("Red / unavailable","Check Stop, card availability, capacity and take length. Cancel a failed preview with T8. A named set already called A5 occupies A5.","The browser card’s status reports persistence. On storage failure or a conflicting tab, a change can remain in this tab only."),
    ]),"Repeat with Labels and OLED off. Select a filled pad and check that T1 stays dark while T2 and T3 light.",
    "Browser prototype")

slots = [("Set|"+str(n),"s") for n in range(1,13)]
panel("names","F","Files   /   Named sets", "Use this directory to reach older names. T6 switches to Pad slots. A numbered pad selects an entry in the list.",
    [[("Save as","m"),("Load *","s")]+["–"]*5+[("Use at|boot","a")], slots[:8],slots[8:]+["–"]*4,
     ["–"]*5+[("ESC","r"),"–","–"],empty],
    [("Directory order","Only occupied entries light up. K1 moves through the list. Choose a set before Load or Use at boot. F4 closes Files from here. Browser shortcuts duplicate the pad actions."),
     ("Names on demand","With OLED off, press T5 once to spell the selected name across the grid. T5 again stops it. The display returns to the current pad lights. No action words scroll."),
     ("!Watch the confirmation","Save as opens the keypad. OK opens a review. For Boot or Load the action pad itself opens review. Release it and tap the one lit track button once. F4 cancels.")],
    "Use T6 to return from Pad slots. Choose a numbered entry, turn OLED off and tap T5. Press T5 again to see the list.",
    tracks=["Save","Replace","Boot","Load *","Name","Slots","–","–"],knobs=["File"]+["·"]*6+["Main"],
    lower="* Only Night 8 has B1 Load and T4. T1–4 are active only for their own reviews. T5 is virtual, with OLED off. T6 switches from the directory. K2–7 keep their host assignments.",marker="All Files demos")
panel("keypad","F","Files   /   Name keypad", "Save as opens this alphabet. Letters fill the first five columns in reading order. Digits occupy the right side.",
    [color(list("ABCDE"),"s")+color(list("123"),"a"),color(list("FGHIJ"),"s")+color(list("456"),"a"),
     color(list("KLMNO"),"s")+color(list("789"),"a"),color(list("PQRST"),"s")+[("ESC","r"),("0","a"),("DEL","r")],
     color(list("UVWXYZ"),"s")+[("Space","g"),("OK","m")]],
    [("Write and correct","Insert letters, digits and interior spaces. Turn K1 to move the insertion point. H4 deletes the previous character. F4 abandons the draft. T5 spells the draft only on request."),
     ("Review before writing","H5 previews the destination. T1 saves a new name. T2 replaces an existing one. The separate boot choice takes T3. F4 in a save review returns to the draft."),
     ("!Existing names count","Use 1–24 characters. Outer spaces and reserved names fail. A5 typed here and A5 chosen in Pad slots refer to the same entry. A named set such as JAZZ 90 stays in Names.")],
    "Enter JAZZ 90 using E2, A1, F5 twice, G5, H3, G4. Tap H5. Check the lit track button, then F4 to keep editing.",
    tracks=["Save","Replace","–","–","Name","–","–","–"],knobs=["Cursor"]+["·"]*6+["Main"],
    lower="While editing, T1 and T2 are idle. One lights only after OK. With OLED off, T5 spells the draft. Stop the text before entering more characters. K2–7 keep their host assignments.",marker="All Files demos")
panel("c-picker","C","Chooser   /   Ten pages", "Hold Shift and tap Select, the lowest right button above Stop. Release both. Choose a lit pad.",
    [color(picker[:8],"m"),color(picker[8:],"s")+["–"]*6,empty,empty,empty],
    [("Release to enter","The chooser stays open after the chord. Blue means available. A held destination turns white and can be previewed on the OLED. Release to switch. Green stays on the current page."),
     ("Cancel without changing","Repeat Shift + Select or choose green. Dark pads have no destination. The Test all 40 checkbox adds temporary violet test positions for checking the grid."),
     ("!Keep Sustain musical","Choose method B for Shift + Select. Method A tests Shift + Sustain. With method A a pedal-first chord has a 40 ms window, which can complicate live sustain.")],
    "From Drums, open the chooser and hold B1. Release for Steps. Use Shift + T3 to return, then open H1 for Files.",
    tracks=empty,knobs=empty[:7]+["Main"], side=["–"]*4+["Cancel|+ Shift"],marker="Default method B",
    lower="T1–8 have no ordinary track action in the open chooser. K8 controls Main. Piano keys stay musical. Use Shift + T3 to back out. Play, Stop and Record are separate from pad selection.")
add("c-controls","C","Chooser   /   Track and knob controls", "On a music page, a right button selects one job for all eight track buttons. The green lamp shows the current job.",
    table(["Button","What it changes","How to use it"],[
        ("Clip Stop / Solo","Clip Stop makes each T button stop that track’s clip immediately. Its lamps show enabled tracks. Solo makes T buttons toggle individual solos.","Check the active right button before touching T1–8. Merely choosing the mode does not stop or solo a track."),
        ("Mute / Rec Arm / Select","Mute toggles sequencer tracks. Rec Arm focuses a track and changes its arm state. Select changes focus alone.","This row controls tracks, separate from the audio strips. In Files, use the confirmation or slot assignments instead."),
        ("Shift + T1 / T2","Show the first or second group of inputs in Patchbay. Show tracks 1–4 or 5–8 in Lanes. Else move track focus back or forward.","Shift + T3 goes to the previous page. Shift + T4 goes to the next page. Entering a page restores Device knobs."),
        ("Shift + T5 / T6","T5 selects levels. T6 selects pans. K1–7 then follow Bass, Pluck, Reed, Pad, Kit, Echo, Room. Center pan is 64.","K8 always controls Main from 0 to 127. Files keeps K1 for browsing or the name cursor."),
        ("Shift + T7 / T8","T7 selects sends. K1–5 step through Off, Echo, Room and both. K6–7 trim the two returns. T8 restores Device.","The diagrams show Device assignments. Hold Shift on Mixer, Sends or Patchbay for temporary pan where available."),
        ("Play, Stop, Panic","Play pauses or continues. Stop rewinds and disarms. Shift + Stop enters Panic. Shift + Play restores input.","Start playback separately after Panic. See the recording sheet for the difference between arming and recording."),
    ]),"Select Mute and tap T1 twice. Choose Select again. Switch to Pan, then Device and check the knob labels.", "Shared on music pages")
add("c-record","C","Chooser   /   Record a take", "Recording follows the selected track and the Keys to Record cable. Check both before the first note.",
    table(["Moment","Gesture","Expected result"],[
        ("Prepare","In Patchbay, use the first source bank. Make sure F1, Keys to Record, is live. Choose Select at the right and tap the track button.","The track must be enabled. A music cable to an instrument lets you monitor the key. A separate Record cable feeds the recorder."),
        ("Stopped","Shift + Record switches between starting on Play and starting on the first note. Press plain Record to arm the selected track.","Armed means waiting. Use On Play for a deliberate rest at the start. First note is useful for playing straight into a phrase."),
        ("Start on Play","Press Play after arming. Leave a beat, then play.","The gap belongs to the take. The Record lamp changes from armed to recording."),
        ("First note","Play a routed key on the APC piano. A guest keyboard, page selection or a drum preview does not trigger this recording.","The first musical key starts the take. In Steps release any held step first, or the key will edit that step instead."),
        ("Running","Press Record to start a pass while playing. Press it again to close the pass. Stop rewinds and disarms.","A recorded pass and the written pattern are separate. Editing a step can leave a recorded note at the same time."),
        ("Other demos","Night 8 records piano and pad hits onto track 4. In Surfaces and the Rig editors Shift + Record requests Undo.","Do not use Shift + Record as a start preference in the older editors. "+jump("legacy","Compare the shortcuts.")),
    ]),"Arm with On Play. Leave the first beat empty. Stop, then use Play to check that the rest is still there.", "Transport")

def drums(group):
    sampled = group == "N"
    kits = ("Pocket Deep Low Loose Tight High Air Glass" if sampled else "Pocket Low Disco Brush Bright Deep Dust Ping").split()
    sounds = ("Kick Snare Hat Open Clap Low High Ride" if sampled else "Kick Clap Hat Rim Tom Bell Wood Crash").split()
    rows = [color(kits,"g")]
    for start in [0,4]:
        for pair in [(96,127),(32,64)]:
            rows.append([(sounds[start+i]+"|"+str(pair[j]),"msav"[i]) for i in range(4) for j in range(2)])
    info = [("One square of four","Each instrument has four pads. Bottom left is softest at 32. Bottom right is 64, upper left is 96 and upper right is hardest at 127. Each tap triggers one hit.")]
    if sampled:
        info += [("One kit, eight speeds","The top row plays Pocket at 100, 67, 75, 89, 106, 119, 133 or 150 percent of normal speed. K6 changes the same choice. New hits follow the new tuning."),
                 ("Track 4","A pad hit can start a First note take here. Recorded hits play back using the saved kit tuning. K4 scales new drum hits. Open means open hat.")]
    else:
        info += [("Kit choice","The top eight pads change kit. Each of the lower blocks keeps its position. K1–7 have no Device action on this page. Shift + T5 selects strip levels."),
                 ("!Preview only","Hits audition the kit. They do not start a First note recording or add notes to Steps. Night 8 has a different sound layout and records pad hits.")]
    panel(group.lower()+"-drums",group,"Drums   /   "+("Pocket" if sampled else "Eight kits"),
          "Row 1 changes "+("the tuning of one sampled kit." if sampled else "kits.")+" The other four rows give eight instruments, four velocities each.",
          rows,info,"Tap A3, B3, A2, B2. These four pads play Kick from softest to hardest. Repeat on the next pair of columns.",
          knobs=night if sampled else empty[:7]+["Main"],marker="G1")

def music(group):
    c = group == "C"
    v = group == "V"
    key = group.lower()+"-"
    tracks = rig_names if v else track_names
    home = players if v else stock
    sources = "Keys Pads Kick Clap Hats Rim Bass Pluck Pad Lead".split() if v else ["Keys"]+track_names+["Thru"]
    dest = home[:5]+["Record"]+(["–","–"] if v else ["Thru","Out"])
    rows = []
    for r,src in enumerate(sources[:5]):
        rows.append(["–" if name=="–" or (v and r and col==5) else
            (src+"|"+name, "msavm"[r]) for col,name in enumerate(dest)])
    panel(key+"patchbay",group,"Patchbay   /   MIDI cables", "A row sends MIDI. A column receives it. Tap an intersection to connect it, then tap it again to disconnect.",
        rows,[
            ("Switch sources", ("Shift + T1 and T2" if c else "T1 and T2")+" choose the banks. This map shows the first group. The second group reads "+", ".join(sources[5:])+" from top to bottom."),
            ("What lights mean", ("01–05 are players. Empty player positions stay dark until a synth occupies them. Only Keys can feed Record at F1. The last two columns have no destination." if v else
              "Dim blue is open. Green is live. Blinking cyan marks a delayed cable, such as Thru into itself. Amber pulses for an absent destination. Yellow waits for a change.")),
            ("Controls", ("T3 is unused. T4–8 choose an input row, with no detailed inspector here. Shift turns K1–7 into pans." if v else
             "Keys begins connected to Pluck and Record. "+("Out starts absent. There is no Out switch in this layout. Hold Shift to pan K1–7." if c else
             "T3 toggles simulated Out. T4–8 inspect a visible input row. Hold Shift to pan K1–7.")))
        ],"Select bank 1. Find the Keys to Record cable at F1. Toggle it twice and leave it enabled for recording.",
        tracks=None if c else ["1–5","6–10","–" if v else "Out"]+sources[:5],marker="A1" if c else "Right 1")
    pitch = ["D2 E2 F2 G2 A2 B2 C3 C♯3", "D1 E1 F1 G1 A1 B1 C2 C♯2"] if v else [
        "D3 E3 F3 G3 A3 B3 C4 C♯4","D2 E2 F2 G2 A2 B2 C3 C♯3"]
    stepknobs = ["Pitch","Velocity","Gate","Chance","Swing","Transp.","Step","Tempo" if v else "Main"]
    panel(key+"steps",group,"Steps   /   Edit one track","Row 1 chooses the track. Rows 2 and 3 cover its first 16 steps. The bottom two rows choose pitch.",
        [color(tracks,"m")]+[color(["Step|"+str(n) for n in range(start,start+8)],"s") for start in [1,9]]+
        [color(row.split(),"v") for row in pitch],
        [("Tap or hold","Tap and release to write or erase a note. Shift + tap only selects. Hold a step and play a piano key to write pitch and velocity. That key is captured by the edit."),
         ("Choose a pitch","A pitch pad sets the next note or changes the held step. The example pitches are for "+tracks[0]+". White follows playback. Amber marks a live take. A plus indicates stacked notes."),
         ("Fine controls","K1–4 adjust pitch, velocity, gate and chance. K5–7 change swing, transpose and step. "+
          ("K8 changes tempo, even without Shift." if v else "K8 stays on Main." if c else "K8 is Main. Shift + K8 adjusts tempo."))],
        "Hold B2, play Q and release both. Step 2 should contain C4. Shift + tap B2 to inspect without erasing.",
        tracks=None if c else tracks,knobs=stepknobs,marker="B1" if c else "Right 2")
    panel(key+"lanes",group,"Lanes   /   Four tracks at once","Rows 1–4 each show eight steps. The four bottom-left pads pick the tracks and the half of the bar.",
        [[(name+"|"+str(n),"msav"[i]) for n in range(1,9)] for i,name in enumerate(tracks[:4])]+
        [color(["Tracks|1–4","Tracks|5–8"],"s")+color(["Steps|1–8","Steps|9–16"],"v")+color(["Mute|row "+str(i) for i in range(1,5)],"r")],
        [("Choose a window", "A5 and B5 choose groups of four tracks. The second group is "+", ".join(tracks[4:])+". C5 and D5 pick steps 1–8 or 9–16."),
         ("Write across rows","Tap a cell to toggle its written note and focus its track. New notes use the lane’s default pitch. Use Steps for precise pitch and velocity edits. A recorded take can remain audible."),
         ("Mute a visible row","E5–H5 toggle the four visible track mutes. K1–7 adjust strip levels. "+
         ("K8 changes tempo." if v else "K8 stays on Main." if c else "Shift + K8 changes tempo."))],
        "Tap B5, D5, then A1. That last pad now edits step 9 on "+tracks[4]+". Tap it again to undo the toggle.",
        tracks=None if c else tracks,knobs=home[:7]+["Tempo" if v else "Main"],marker="C1" if c else "Shift + Right 2")
    panel(key+"patterns",group,"Patterns   /   Launch clips","Each column is a sequencer track. Hold Shift to reach slots 5–8 on the same four rows.",
        [color([t+"|"+str(r)+" / "+str(r+4) for t in tracks],"msav"[r-1]) for r in range(1,5)]+
        [color(["All|"+str(t) for t in range(1,9)],"a") if c else color(["Mute|"+name for name in tracks],"r")],
        [("Read the pair","A number pair gives plain and shifted slots. Tap one pad to focus that track and launch its clip. Green is active, amber blinks while queued and dim blue marks an empty slot."),
         ("Time the switch","When stopped, selection applies immediately. During playback the requested clip waits for the next bar. A whole scene launches one slot across all tracks."),
         ("!Check the bottom row",
          "A5–H5 launch whole scenes 1–8. Select Mute at the right and use T1–8 to mute tracks. In Surfaces and the Rig editors, the bottom pads mute." if c else
          "A5–H5 toggle individual track mutes. T1–8 launch whole scenes 1–8. In the chooser, the bottom pads launch those scenes.")],
        "Choose B2 for "+tracks[1]+" slot 2. Hold Shift and choose B2 for slot 6. Check which tracks changed.",
        tracks=None if c else ["All "+str(i) for i in range(1,9)], marker="D1" if c else "Right 3")
    faders = None if c else ["Center"]*7+["Pan"]
    mutes = color(["Mute|"+name for name in home],"r")
    if v:
        mutes[7]="–"
    pan = ("Hold Shift for temporary pans on K1–7. Shift + T6 selects Pan until you change banks. Center is 64." if c else
           "T1–7 center one pan at 64. T8 latches pan or level. Hold Shift to reverse the current choice temporarily.")
    panel(key+"mixer",group,"Mixer   /   Balance the mix","Columns are audio strips. Each cell sets a level. The bottom pad mutes the strip without losing its level.",
        [color([s+"|"+str(level) for s in home],tint) for level,tint in zip((100,75,50,25),"mmsa")]+[mutes],
        [("Set a level","Top to bottom, the four presets are 100, 75, 50 and 25 on a 0–127 scale. Use the matching knob for fine control, silence or extra headroom. K8 adjusts Main."),
         ("Pan a strip",pan),
         ("!Strip or track", ("01–05 follow the player slots. Absent players have no working level pads. X and Y are returns. H5 has no Main mute." if v else
          "Bass through Kit are sources. Echo and Room are returns. H5 mutes Main. Strip mute silences every source feeding that strip. Track mute only affects the selected sequencer track."))],
        "Set "+home[1]+" to 50 at B3. Mute and unmute with B5. Check that the level is still 50.",tracks=faders,marker="E1" if c else "Right 4")
    sends = []
    for r,cmd in enumerate(["Left","Right",home[5],home[6]]):
        sends.append(color([name+"|"+cmd for name in home[:[7,7,5,6][r]]],"mmav"[r])+
                     ["–"]*(8-[7,7,5,6][r]))
    panel(key+"sends",group,"Sends   /   Route audio","Tap to toggle one output path. Several paths can be on together. A dash marks an unavailable connection.",
        sends+[mutes],
        [("Rows 1 and 2","Route a strip directly to Left or Right. Removing both leaves any effects paths in place. K1–7 trim strips, K8 sets Main. "+("Unoccupied player slots stay dark." if v else "")),
         ("Rows 3 and 4","A–E send to "+home[5]+" or "+home[6]+". F4 sends "+home[5]+" into "+home[6]+". A return cannot feed itself or route back upstream. Main has no send path."),
         ("Row 5 and pan","Bottom pads toggle strip mute. "+pan)],
        "Trace a return chain. Find the "+home[1]+" send at B3, the link at F4 and the last return’s stereo outputs at G1 and G2.",
        tracks=faders,marker="F1" if c else "Right 5")

music("C")
drums("C")
values = [0,18,36,54,73,91,109,127]
panel("c-voice","C","Voice   /   Tone and keyboard routing","Each of the first four rows sets one instrument’s tone. The bottom row manages keyboard cables and resets.",
    [color([name+"|"+str(v) for v in values],"msav"[i]) for i,name in enumerate(stock[:4])]+
    [color(["Hear|"+name for name in stock[:4]],"m")+color(["Reset|"+name for name in stock[:4]],"a")],
    [("Choose a tone","The eight columns span 0 to 127. Tap to set the nearest value, then trim with K1 Bass, K2 Pluck, K3 Reed or K4 Pad."),
     ("Hear means connect","A5–D5 toggle the Keys cable to each of the four instruments. Play a piano key to hear the result. More than one connection makes a layer."),
     ("Reset one instrument","E5 resets Bass to 34. F5–H5 reset Pluck, Reed and Pad to 80. The reset leaves the cables alone. Night 8 uses Voice for a keyboard split.")],
    "With Pluck connected, hold a piano key. Choose A2 and H2 to compare the extremes, then reset it at F5.",
    knobs=stock[:4]+["–"]*3+["Main"],marker="A2")
panel("c-space","C","Space   /   Two returns","Choose the effects, set return levels and route source audio to return A or B.",
    [color(["A|"+str(n) for n in values],"a"),color([s+"|to A" for s in stock[:5]],"a")+["–"]*3,
     color(["B|"+str(n) for n in values],"v"),color([s+"|to B" for s in stock[:5]]+["A|to B"],"v")+["–"]*2,
     [(bus+"|"+action,"r" if action=="Mute" else tint) for bus,tint in [("A","a"),("B","v")] for action in ["Off","Echo","Room","Mute"]]],
    [("Level and route","Rows 1 and 3 set return levels. K1 trims A and K2 trims B. Rows 2 and 4 toggle the five source sends. F4 connects A into B."),
     ("Choose the processor","A5–C5 select Off, Echo or Room on A. E5–G5 do the same on B. D5 and H5 toggle return mutes. A mute preserves the processor choice."),
     ("Compare Sends","Sends exposes stereo destination switches too. Space adds a processor choice. The names Echo and Room on the other pages refer to the two return strips.")],
    "Choose Echo on A with B5, then Room on B with G5. Inspect the A to B path at F4.",
    knobs=["A level","B level"]+["–"]*5+["Main"],marker="B2")
