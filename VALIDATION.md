# v2.0.0 verification scope

The recognition change is restricted to the period after successful interlaced preset selection in ptv_native_route. The display flag 0x27 on mode 0x6D1 is accepted only for scaled geometry with the existing scanout, aspect and stability checks. Original register values remain available for logging and all access decisions.

Host-side evidence from Issue #1 (FIX27 snapshots, overlapping rows possible)
- r57zone, comment 8191034852, 698 x 360. 64 complete scaled rows with adjacent recognition metadata.
- krtonio, comment 8195775788, 698 x 480. 78 complete scaled rows with adjacent recognition metadata.
- The two sets classify as scaled after select, unknown before select. Rows without adjacent recognition metadata were excluded. A missing DMA match remains unknown.
- 04g FIX26 snapshots, 18 complete rows with adjacent recognition metadata, unchanged.
- Tests include 03g EXP08, 04g FIX13 GE and FIX18 native observations. API availability, timing, repeated HOME transitions and storage failures are simulated.
- The host test suite cannot verify actual PRX loading, timing, video output or real recovery on PSP. Retest Auto on 03g/04g/09g and GE on 03g/04g, with logging off and on, before publishing. Check title idle, movies, HOME recovery and exit.
