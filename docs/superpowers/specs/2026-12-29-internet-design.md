# Internet Data: Design

Agreed with the owner on 2026-12-29 after five rounds. The rules in use are in `docs/internet.md`; this is the plan.

**Why:** the weather (now and the days ahead) and how good the night is for observing are the two things the watch cannot
compute. A phone cannot give a watch internet or weather without an application of ours, so the watch joins known
Wi-Fi networks now and then.

**Approaches:** Bluetooth with a phone application (rejected: an application to write and keep alive for two
systems); the phone's hotspot or any known Wi-Fi, joined by the watch (chosen); a radio broadcast like the US weather
radio (rejected: no receiver, one country).

## Steps

1. Networks, switch, interval, time and daylight saving, the Wi-Fi icon's states, event log. **Done 2026-12-29**, tried with
   the owner's network.
2. Weather: now, hours, days; its corner icon. **Done 2026-12-29.**
3. The sky tonight (cloud, seeing, transparency) and the observing icon. **Done 2026-12-29.**
4. The sea: now and days. **Done 2026-12-30**; the sea bulletin is left for later. The nearest airport's measurement was left out (the owner, 2026-12-30): nearly the same rows as Now from a place that can be
   far away (46 km in the owner's case), rarely needed, and its service answers only over HTTPS (tried on the board: it works, 0.8 s, but needs
   mbedTLS's dynamic buffers and 3 KB more stack; 20.8 KB of internal heap left at the tightest moment).
5. The ISS: next pass and coming passes **done 2026-12-30**, not in the tray (the owner). Then the rest, mock-ups agreed on 2026-12-30: the Sun, the magnetic field and the Kp icon; earthquakes and the tray; asteroids and launches; the radar last **done 2026-12-30** (its trial looked good).

## Pages

- **Weather:** now, hours, days, sea, sea days, sea bulletin, radar.
- **Sky:** tonight, ISS, the Sun (spots, flares), magnetic field (Kp), earthquakes, asteroids, launches (the last two **done 2026-12-30**, with the comet). No comets' part (the owner, 2026-12-30): one bright
  enough for binoculars is a row among the asteroids, marked as a comet, and on the Earth face a sign on the Sun's orbit in its direction.
- The sea parts are shown by default, but only where there is a sea (the owner, 2026-12-30). The sky page's parts are shown by default too, but for the asteroids and the launches (the owner, 2026-12-30); the radar hidden. Only shown parts ask for data; each
  shows its time and source. Both pages are hidden while the internet is off. No large maps.
- Earthquakes: within 300 km from M 3 and, up to 600 km, from M 5, all four set in the portal (the owner, 2026-12-30); a silent sign for a new one,
  no warning text. **Done 2026-12-30.**
- Day bars in fixed temperature colours, blue for cold to red at 45 degrees Celsius; the help page explains them.

## Faces

- Default faces: 7 (large digits) weather and observing icons, 14 (sundial) weather, 13 (the Sun's day, Earth) Kp.
  Nothing is drawn without data or with very old data; "Load the default faces" does not switch the internet on.
- Kp icon: the number with field lines at both sides: 0 to 3 green, 4 yellow, 5 and 6 orange, 7 and more red. From Kp 4 two pairs
  of the same lines stand around the Suns on the faces.
- The tray: up to four small signs along the corner arcs, beside the top line's text (from the middle when there is
  none; a long text is cut with "..."), the most important nearest the text: a new earthquake, Kp from 5 or a strong flare, storm or heavy rain,
  a running countdown or stopwatch, updates failing for long. No alarms, no setting; a sign goes once opened. **Done
  2026-12-30**, the rules now in `docs/face.md`.
- Wi-Fi icon: `docs/face.md`.

## Sources (no account, key or permission)

Open-Meteo (default; also the sea), MET Norway (second choice), 7Timer (seeing), WWMIWS
(sea bulletins, its terms still to be read), CelesTrak, NOAA SWPC, JPL, Launch Library, MPC, EMSC and USGS, RainViewer. MGM's
service asks for a permission: left out. A service that needs an account only if a user asks for it, through the portal.
