# Range injury model · 24 December 2026

The owner approved a shared physiological model, persistent local damage,
possible natural recovery, irreversible death and direct treatment.
This first playable stage connects the patrol and guard. It follows master
v0.3 §§4–7, 10 and 13, corrections C09–C11, C14–15 and C35, and the
[simulation](../architecture/SIMULATION.md) and [pose](../architecture/PRESENTATION.md)
contracts. The player currently has no incoming injury path.

## Design evidence and decisions

- [ACE3 wounds](https://ace3.acemod.org/wiki/framework/medical-framework)
  separate pain and bleeding. [Its settings](https://ace3.acemod.org/wiki/feature/medical-system)
  also document a timed arrest model. Ridge tracks individual wounds and
  accumulates oxygen deficit. Time to death depends on the remaining
  circulation, breathing and previous deterioration.
- [Reforger's equipment guide](https://reforger.armaplatform.com/news/boot-camp)
  illustrates local injury and treatment. Reusing joint frames preserves
  the existing gaps between limbs, avoids a second unposed hit model and
  gives future treatment a moving local target. An equipment-only hit can
  stop before tissue. The projectile terminates at the first soldier.
- The [MSD overview of shock](https://www.msdmanuals.com/professional/critical-care-medicine/shock-and-fluid-resuscitation/shock)
  informed the relationship between circulation, oxygen supply and ongoing
  deterioration. [Head trauma](https://www.msdmanuals.com/professional/injuries-poisoning/traumatic-brain-injury-tbi/traumatic-brain-injury-tbi)
  and [fainting](https://www.msdmanuals.com/home/heart-and-blood-vessel-disorders/symptoms-of-heart-and-blood-vessel-disorders/fainting)
  informed separate routes to loss of consciousness. All dimensions,
  rates and thresholds are fictional tuning for gameplay. No clinical or
  ballistic accuracy is claimed.
- [Position based dynamics](https://diglib.eg.org/items/deb0a7a1-2ddf-496f-889a-fe0df1feeb73)
  motivates projecting link and floor constraints after gravity.
  A fixed prone clip would discard the initial pose. A continuously
  simulated skeleton would also spend time on healthy and settled actors.
  The range uses six moving points during collapse, reconstructs limbs,
  settles and blends back towards the current scripted stance on recovery.

## Ownership and limits

The simulation passes the actual swept direction and impact velocity.
**anatomy.hpp** orders intersected sections and clips the local path to
scenery and remaining traversal allowance. The first hit still supplies
the original contact effect. Coverage values for the existing equipment
are provisional. They never damage or wear out the item.

**physiology.hpp** stores per-wound joint coordinates, time, severity,
loss rate and affected structures. It combines local loss rates and
updates the injured patient's circulation, pulse, pain, oxygen, breathing,
limb capacity and awareness at 100 Hz. A patient can lose mobility while
awake. Waking requires sustained improvement. Dead patients stay dead.
Bleeding currently persists until death or reset, including after a
temporary recovery. Arrest and death are separate, but no treatment can
reverse arrest in this build.

**actors.hpp** owns medical state by validated actor slot. Only changed
poses publish. Allegiance survives collapse. Access is derived from
the current state, so the existing inventory checks also revoke access
on waking. No kit is generated or copied on death. Replay compares
the medical roster before every reset and at the end. Wound histories
remain outside the per-input actor snapshots. There is no disk save or
network protocol change.

This is a range-scale approximation. Walking and rifle pose show impairment.
The scripts cannot crawl, switch hands or administer aid. The fall solver
approximates contacts with terrain and boxes. Equipment, individual fingers,
self-collision, bodies falling on one another and uneven ground still need
work. The solver can leave visible clipping. The existing blast demonstration
remains cosmetic. Player symptoms, treatment, visible bleeding, fracture
presentation, hearing injury, mission respawn and advanced care are pending.

## Verification

The first fall sweep found a joint centre 22.5 cm below the grid and a
maximum link ratio of 1.23. Projecting knee and elbow bends onto a feasible
circle and limiting reach corrected both. Across 640 cases covering both
scripted roles, every tenth phase and both fall directions, all settled
within 300 ticks. The lowest joint centre measured 6.8 cm and the maximum
link ratio was 1.00. This measures joints, not the entire mesh.

The first graphics regression caught a change on the impact frame. The
physiology still updates immediately, with injury-driven motion starting
on the next step. The original image equality check passes.
[Two rendered frames](../ridge-fall.jpg) show the fall and settled pose.

Linux `python3 tests/build.py --render` passed including offscreen Mesa
25 llvmpipe. Targeted ASan and UBSan passed on tests/range.cpp with leak
detection disabled. Tests exercise local anatomy, coverage, interruption
of circulation, natural recovery with persistent disability, access on
wake, death, looting the original weapon, escape from an expanding hull,
reset, serial and pooled execution and replay. Native Windows remains
[untested](../WINDOWS.md#injury-and-recovery).

## Comparison with 5262072

GCC 14.2 -O2 on a shared Linux x86-64 AMD EPYC 9V74 host. Four runs per
build, prior/current/current/prior twice. Each run verified replay.

| Median | Prior | Medical |
| --- | ---: | ---: |
| 10,000 outdoor ticks, five cycles of 80 shots | 681.0 ms | 690.9 ms |
| Peak RSS for 30,000 alternating look inputs on the grid | 27,366 KiB | 27,512 KiB |

The timing median increased 1.45% with overlapping ranges (630–816 ms and
638–748 ms). Memory increased 146 KiB. Neither workload measures large
numbers of wounded actors, repeated long wound histories or Windows FPS.
