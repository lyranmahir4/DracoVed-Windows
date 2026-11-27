# DracoVed — Astrology Workbench

A desktop astrology application written in C++17 with Qt 6 Widgets. It uses the Swiss Ephemeris for calculations.

## Workbench layout
- **Top:** menu bar with a Sidereal/Tropical switch, one tab per open chart, and an info strip (born, zone, place, Asc, current dasha or sect).
  - Chart data, New and Open buttons lead to one dialog with the saved charts, search, tags, notes, import and export.
- **Left (Controls):** calculation and display options, plus the transit time with step buttons.
- **Centre:** mode tabs (Vedic: Natal, Dasha, Transits, Returns, Gochara, Lunations; Western: Natal, Transits, Progressions, Returns, Lunations) showing one large chart. Vedic natal has D1/D9 sub-tabs.
- **Right (Info):** positions table, then tabs: Dasha and Transits (Vedic); Aspects, Transits and Cusps (Western).
- **Bottom:** status bar with ayanamsa, house system and Julian day.
- Ctrl+B and Ctrl+J hide the side panels; F1 lists all keyboard shortcuts. Ctrl+C copies selected table rows.
- **Hover and select:** hovering a planet in the chart or wheel shows a details card. Clicking it (or its table row) selects it everywhere:
  - in the chart, the wheel and every table;
  - in the selected-planet card at the top of the Info panel;
  - on the wheel, its aspect lines stand out and the rest fade;
  - in the aspect list, its aspects are highlighted and moved to the top.
- **Vedic depth:**
  - divisional charts D1, D3, D7, D9, D10 and D12, plus the Moon chart (Chandra lagna), switched with Alt+Shift+1…7;
  - dignity (Ex, MT, Own, Deb) in the charts, in the positions table and on the planet cards;
  - graha drishti: selecting a planet shades the signs it aspects, in both chart styles and in the Houses tab;
  - **Houses** tab: sign, lord and where it sits, occupants, and which planets aspect each house;
  - **Upcoming** tab: sign changes and retrograde/direct stations over the next 12 months, with the natal house each falls in;
  - Dasha view: four timeline bars (Maha, Antar, Pratyantar, Sookshma). Clicking a period drills down and jumps to it in the list.
- **Western wheel:**
  - All four angles (AC, DC, MC, IC) are drawn from the true Ascendant and Midheaven in every house system, labelled outside the wheel with their sign and degree. Hover an angle for its card; click one to select its axis.
  - Planets show degrees and minutes, and crowded groups fan out evenly around their true positions; ticks on the ring mark the exact degrees.
- **Date format** (View > Date format, or Dates in the Controls panel): 25 November 2026, 25 Nov 2026 or 2026-11-25, used for every date in the app. Narrow table cells use the short month name. Saved chart files always store ISO dates, whatever is chosen. Chart search matches both forms.
- **Transits: Only / Over natal** (Controls, Vedic): Over natal draws the natal planets on the inner half of each sign and transits in blue on the outer half (North Indian: transits listed under the natal planets).

## Features
- **Natal chart**: planets, Rahu/Ketu (mean or true node), Ascendant and MC, and house cusps.
  - Shown as a Western wheel, a North Indian chart or a South Indian chart.
- **Zodiac**: tropical or sidereal.
  - Ayanamsas: Lahiri, KP, Raman, Yukteshwar, True Chitra and Fagan/Bradley.
- **House systems**: Placidus, Koch, Whole Sign, Equal, Porphyry, Regiomontanus and Campanus.
  - Tropical only. Sidereal (Vedic) mode always uses whole-sign houses from the Ascendant, the same as its charts.
- **Aspects**: natal aspects with orbs, marked as applying or separating.
  - **Aspect symbols on lines:** each aspect line carries its symbol (□ square, △ trine, ✶ sextile, ☍ opposition, ⚻ quincunx) on a small disc in the middle, in the line's colour. Tightest orbs are placed first; a symbol that would cover another slides along its line, or is left out if there is no room (the hovered line always shows its symbol). Lines faded by a focused planet carry none. Hovering a symbol hovers its line. Display → *Aspect symbols on lines* turns them off.
  - **Hover an aspect line** on the Western wheel (any view) for its card: both points with their chart (natal, transit, progressed, lunation, return), sign, degree and house; the aspect, its nature (positive / negative / neutral), how far apart the points are, the orb, applying or separating, and which kind of line it is. The line is drawn on top and the other lines dim; its two planets (or angle) are marked. Planets and angle labels take priority over lines; clicking a line keeps the current selection. Conjunctions are a short arc on the aspect circle between the two points with a ring halfway (its ☌ symbol sits there, stepped inwards on a stem when crowded); hoverable like the lines.
  - **Totals** (Western wheel, bottom-right corner): positive (trine, sextile), negative (square, opposition) and neutral (conjunction, quincunx) counts of the rows in the Aspects tab, with the net (positive − negative) and the total. A line under the title says what is counted (natal chart, return chart, transit → natal, …) and "major" when only major aspects are shown; the wheel then leaves out the quincunx lines too, so its lines match the totals.
  - **Natal orb** (Western Calculation section, default 8°) sets the conjunction/opposition orb; squares and trines use 7/8 of it, sextiles 5/8, quincunxes 3/8. It also applies to return charts.
  - Aspects to the **Ascendant and Midheaven** are included (Western). Their lines are always drawn on the wheel, from the planet to the AC or MC point (a conjunction is an arc with a ring, like other conjunctions; the planet end has a dot); hover or click AC/DC or MC/IC to bring that axis's lines forward; an opposition to the AC is a conjunction to the DC.
  - The **orb box** (Transit orb / Prog orb / Lun orb) applies wherever a second chart is shown: every line and Aspects-tab row there uses it. Transits (and Returns with an overlay), Progressions and Lunations each keep their own value (defaults 2°, 1°, 3°). Returns with an overlay list the overlay-to-return aspects drawn on the wheel. **Natal orb** applies only where a chart's own aspects are listed (Natal, a return on its own). Each is shown only in the views it affects.
- **Transits**:
  - A bi-wheel (or gochar chart) for any moment, with day and month stepping.
  - Transit-to-natal aspects within an adjustable orb.
  - Western wheel: the gear in the chart's top-right corner picks the aspect lines: **transit → natal** (solid, the default) and/or **transit → transit** (dashed). Transit ends of a line carry a blue dot, and a key in the bottom-left corner says which line is which. Quincunxes are dotted.
  - The Aspects tab (columns TRANSIT / ASP / TO, the second point marked "natal" or "transit" in blue) lists exactly the lines selected; the Transits tab's aspect column follows the same choice ("tr" marks a transiting planet).
  - **Vedic Transits, right panel**: the top table lists the transiting planets instead of natal ones: longitude (R = retrograde), nakshatra and pada, house from the natal ascendant sign (H) and from the natal Moon sign (MO), **Tara** (Tara bala: the nakshatra counted from the Janma nakshatra; Sampat, Kshema, Sadhana, Mitra, Parama Mitra good; Vipat, Pratyak, Naidhana bad; Janma mixed), **Gochara** (good / vedha by … / —) and dignity. Entering the view selects the transiting planet, and its card gives nakshatra, houses from Asc and Moon, Gochara, Tara, dignity, speed, natal planets in that sign and the planet's natal position. Clicking a natal planet on the chart still shows its natal card. The bottom Transits tab is hidden here (the top table replaces it). Tara is shown for reading only; the Gochara graph does not use it.
  - **Vedha** tab (Vedic Transits only): Gochara vedha after Phaladeepika (ch. 26), counted from the natal Moon sign. For each graha: its house from the Moon, whether that house is good, the matching vedha house, and the result: "good result", or "blocked by …" when a planet sits in the vedha house. Good houses → vedha houses: Sun 3, 6, 10, 11 → 9, 12, 4, 5; Moon 1, 3, 6, 7, 10, 11 → 5, 9, 12, 2, 4, 8; Mars, Saturn, Rahu, Ketu 3, 6, 11 → 12, 9, 5; Mercury 2, 4, 6, 8, 10, 11 → 5, 3, 9, 1, 8, 12; Jupiter 2, 5, 7, 9, 11 → 12, 4, 3, 10, 8; Venus 1, 2, 3, 4, 5, 8, 9, 11, 12 → 8, 7, 1, 10, 9, 5, 11, 6, 3. Sun–Saturn and Moon–Mercury never obstruct each other, nor do Rahu–Ketu (always 7 signs apart, they would otherwise block every good node transit). Any of the nine grahas can obstruct; Uranus, Neptune and Pluto are not used. The transit planet's card has a matching "Gochara" line. The Gochara graph is not affected.
  - **Hours** tab (Hora in Vedic; Transits only): the planetary hours of the Transit time's day. Unequal hours: sunrise to sunset in 12, sunset to the next sunrise in 12 (Sun's upper limb, standard refraction). The day starts at sunrise and belongs to its weekday's planet, which rules the first hour; then the Chaldean order Saturn, Jupiter, Mars, Sun, Venus, Mercury, Moon. The hour at the Transit time is highlighted. **Place…** sets where you are (place search; saved); until then the chart's birth place is used. Times are in that place's time zone.
- **Returns** (the Returns tab, in both zodiacs):
  - Solar returns (once a year) and lunar returns (about every 27.3 days), timed to well under a second.
  - Cast for the birth place. In Sidereal mode the return is sidereal (Tajika varshaphal); in Tropical mode it is tropical.
  - ◀ Prev / Next ▶ step through returns (Alt+PgUp / Alt+PgDown). **Now** jumps to the return in effect today (Alt+Home), which is marked "current". Alt+Left / Alt+Right always step the Transit time.
  - In Tropical mode the positions table, Aspects tab, selected-planet card and the ASC / MC strip describe the return chart while it is shown.
  - Times are shown in the chart's own time zone, including daylight saving at the return moment.
  - **Overlay: None | Natal | Transits**:
    - Natal: on the South Indian chart, natal sits inside each sign and the return (blue) outside; on the wheel, natal sits on the outer ring with natal-to-return aspects.
    - Transits: the planets at the Controls panel's Transit time go over the return chart (return inside, transits blue outside; on the wheel, transits on the outer ring with transit-to-return aspects and the transit orb). Hover cards give each transit's return house and aspects. A note appears when the date lies outside the shown return's period.
  - Varshaphal shows Muntha (natal ascendant sign + one sign per year).
  - The **Return** info tab lists return positions with return and natal houses, plus the surrounding returns; click one to open it. The tab appears only in the Returns view.
- **Progressions** (Western):
  - **Secondary**: the chart for one day after birth per year of life (365.24219-day year), for the date in Controls › Transit time ("Progressed to"). Angles move by the solar arc in longitude from the natal MC; the Ascendant and cusps follow from that MC at the birth latitude.
  - **Solar arc**: every natal point, angles included, moved forward by the solar arc (progressed Sun − natal Sun).
  - Shown on the outer ring over natal, like transits: the gear picks progressed → natal (solid) and progressed → progressed (dashed) lines, and the Aspects and Progressed tabs follow it. The corner shows the age, the progressed Sun, Moon, Asc, MC and the arc.
- **Lunations** (both zodiacs): new and full moons and solar / lunar eclipses (total, annular, hybrid, partial, penumbral), exact to about a second and cast for the birth place.
  - Filter All / New / Full / Eclipses; ◀ Prev / Now / Next ▶ (Alt+PgUp, Alt+Home, Alt+PgDown). "current" marks the one in effect now.
  - The lunation chart sits over natal (wheel: outer ring with lunation → natal aspects; South / North Indian: lunation planets in blue). The corner gives the degree, natal house and, for eclipses, the time of greatest eclipse.
  - The **Lunations** info tab lists them around the shown one (eclipses: three years each side) with the Moon's position and natal house; click one to open it. The tab appears only in the Lunations view.
- **Firdaria** (Western; right-panel tab in Natal, Transits, Progressions and Returns): Abu Ma'shar's firdar periods, a 75-year cycle from birth that then repeats. Day births: Sun 10, Venus 8, Mercury 13, Moon 9, Saturn 11, Jupiter 12, Mars 7, North Node 3, South Node 2 years; night births: Moon, Saturn, Jupiter, Mars, North Node, South Node, Sun, Venus, Mercury (the nodes follow Mars). Day or night as the SECT field (Sun above the horizon). Each planetary firdar has seven equal sub-periods, the first ruled by the firdar's lord, then in Chaldean order (Sun, Venus, Mercury, Moon, Saturn, Jupiter, Mars); the nodal firdars have none. Tropical years (365.24219 days). The tab shows the running firdar and sub-period at the Transit time with progress, then every period to age 100 with its sub-periods (dates in the chart's time zone, age at the start), the running ones highlighted.
- **Vedic extras**:
  - Nakshatra, pada and nakshatra lord for every planet.
  - Navamsa (D9) chart with vargottama detection.
  - Vimshottari mahadashas, antardashas and pratyantardashas, with the running periods highlighted.
- **Gochara graph** (Vedic, experimental; Ctrl+Alt+7): Moorthy Nirnaya transit scores after Dr. Pulippani's *Gochar Phaladeepika* (ch. 10, 25, 35).
  - At every sign ingress of a planet (retrograde re-entries included), the transiting Moon's sign counted from the natal Moon sign gives the Moorthy: 1/6/11 Swarna, 2/5/9 Rajatha, 3/7/10 Tamra, 4/8/12 Loha.
  - The score counts the Moorthy only (the conventional good / bad house is not scored). Each selected planet gets an equal share of 1.000, scaled by its Moorthy: benefics (Ju, Ve, Me) score Swarna 1, Rajatha ¾, Tamra ½, Loha ¼; malefics (Su, Ma, Sa, Ra, Ke) score Rajatha 1, Tamra ¾, Loha ½, Swarna ¼. A toggle switches to the halving sequence (1, ½, ¼, ⅛).
  - The zero line is the neutral score 0.625 (halving: 0.375), halfway between each planet's two favourable and two unfavourable Moorthys; +1 means every planet is in its best Moorthy. Green above, red below. Lanes under the graph show each planet's stays, coloured by Moorthy and labelled with sign and house. Hover for the breakdown on any date.
  - Year range, planets (Jupiter, Saturn, Rahu and Ketu by default) and the reference sign (Moon sign or Lagna) are set in the bar above the graph.
  - The Moorthy depends on the minute of the ingress, so the ayanamsa matters: the book's example (Jupiter into Aquarius, January 1998, Moon in Aries) comes out with KP, while with Lahiri the Moon had just entered Taurus.
- **Place search**: type a city and pick it from the list to fill in latitude, longitude and time zone.
  - Uses the free Open-Meteo geocoding API (no key needed; free for non-commercial use). Only the typed place name is sent.
  - Write "City, Region" or "City, Country" (e.g. `Paris, Texas`) to narrow the results.
- **Automatic UTC offset**: worked out from the IANA time-zone database for the exact birth date and time.
  - Includes historical daylight saving and wartime clocks, such as India at +6:30 in 1942-45.
  - Warns when a birth time falls in a skipped or repeated hour at a daylight-saving change.
- **Saved charts**: stored in `%APPDATA%\DracoVed\DracoVed\profiles.json`, with tags and notes. Open charts are reopened at the next start.

## Off-screen snapshot

`DracoVed.exe --snapshot out.png [--tropical|--sidereal] [--mode=N] [--info=TabName] [--lines=tn,tt] [--arc] [--lun=...] [--orb=x] [--natalorb=x] [--overlay=none|natal|transits] [--select=id] [--hoverline=a,b] [--noglyphs] [--minor|--majoronly]` renders the window without showing it (no pop-up, no focus taken), saves a picture and quits. Settings are not saved. Modes: 0 Natal, 1 Dasha, 2 Transits, 3 Progressions, 4 Returns, 5 Lunations, 6 Gochara; `--arc` solar arc, `--lun=new|full|ecl` lunation filter; `--hoverline=a,b` hovers the aspect line between two points through the normal hit test and writes what it hit to `out.png.probe.txt`; ids: body 0..11, 100 + body for the outer ring, 12 Asc, 13 MC.

## Building (Windows, MinGW)
Requirements: Qt 6.10 with the MinGW kit in `C:\Qt` (this also provides g++, CMake and Ninja), and git.

```bat
git clone --depth 1 https://github.com/aloistr/swisseph.git third_party\swisseph
git clone --depth 1 https://github.com/HowardHinnant/date.git third_party\date
mkdir third_party\tzdata && cd third_party\tzdata
curl -L -o tzdata.tar.gz https://data.iana.org/time-zones/tzdata-latest.tar.gz && tar xzf tzdata.tar.gz && del tzdata.tar.gz
curl -L -o windowsZones.xml https://raw.githubusercontent.com/unicode-org/cldr/main/common/supplemental/windowsZones.xml
cd ..\..
build.bat            :: Release build. Use "build.bat Debug" for a debug build.
build\DracoVed.exe
```

## Notes
- **Birth time zone**: picking a place fills it in automatically. Untick "Auto" to type an offset by hand.
  - Latitude is positive for North; longitude is positive for East.
- **Updating time-zone data**: IANA publishes new data a few times a year. Re-download `tzdata` (see above) and rebuild; the build copies it to `build\tzdata`.
- **Accuracy**: positions use the built-in Moshier ephemeris, so no data files are needed.
  - Accuracy is better than 1″ for planets and a few arc-seconds for the Moon, for roughly 3000 BC to AD 3000.
- **Licence**: Swiss Ephemeris is dual-licensed (AGPL or a paid licence from Astrodienst).
  - Personal use is fine. Distributing a closed-source build requires the paid licence.

## Layout
```
src/astro/   Ephemeris wrapper, aspects, Vedic calculations, formatting   (no UI code)
src/data/    Profile storage (JSON)
src/ui/      Main window, chart data dialog, theme, Western wheel, North/South Indian chart widgets
```
