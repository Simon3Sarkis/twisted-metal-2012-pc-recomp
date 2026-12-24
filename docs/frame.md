# framemap: where the time of one picture goes (2026-12-22)
All times ms. "Chain" = the row of stages that decides the picture's length. F = this folder. Runs went through slot.py unless it says otherwise.

## 1. Recorded jobs and their replay
- tests/spu/jobs.cpp, tests/spu/jobs.py (usage at the top of each). Recordings: build/capture/jobs (same in F/jobs): some0 108 jobs (menu), some1 246 (match), picture0 1,002 (two menu pictures), picture1 2,212 (two match pictures). 2.3 GB of game data: never into source control.
- 3,568 jobs replayed translated: 0 different. some0+some1 (354) also interpreted: 0 different; the picture files were NOT interpreted. --mutate: 9 of 9 planted mistakes noticed (one as a hang, 60 s).
- Never seen in the recordings: programs 07 09 12 19. Not recorded because they are no jobs: SPURS itself, tasks 00 02-06, sound 36-41.
- Replay of picture1, sum of the best times: 346.6 on 1 thread, 381.4 on 5, 394.0 on 8, 407.6 on 12, 429.4 on 16 (+24 %). In the game the same jobs took 669.6 (with recording on, cold caches, other load).

## 2. The chain of a match picture (match1: 22 pictures, mean 52.50; old way press3.txt, at 149 s)
| | chain | work on all SPUs | jobs |
|---|---|---|---|
| p14 | 8.61 | 32.70 | 64 |
| graphics thread | 7.21 | - | - |
| p23 | 4.82 | 19.04 | 32 |
| 00 (task, MLAA) | 4.22 | 12.60 | - |
| p34 | 3.84 | 17.73 | 32 |
| p17 | 3.81 | 14.13 | 220 |
| p13 | 3.48 | 16.77 | 64 |
| p32 | 3.43 | 11.32 | 64 |
| p11 (p18 beside it) | 3.04 | 8.82 + 1.78 | 100 + 88 |
| p24 | 3.01 | 14.51 | 160 |
| p33 | 2.92 | 17.95 | 32 |
| p35 | 1.84 | 6.81 | 104 |
| nobody works | 1.29 | | |
| p20 (one job, cannot be split) | 0.92 | 0.96 | 1 |
| p01 | 0.00 | 22.91 | 32 |
- Order: p33, p32 (beside them the graphics thread draws), p14, p23, p17, p24, p13, p11/p18, p35, p20, p11/p18, p35, p34, hand-over by polling, 00, hand-over by polling, graphics thread, flip. One stage after the other, on SPU0-4.
- The graphics thread waits once a picture, for label 420 only (match2: 23 waits in 23 pictures).
- "X takes no time" = at most minus its chain value. All SPU stages gone: about 13-15 left (graphics thread; main thread about 13.5 beside it).
- Check by slowing down (each job of one program takes twice as long, 10-16 pictures with, then without):
  - run slow2: p14 +6.5 +-0.5 (19 pairs), p34 +4.1 +-0.7 (18), p01 +3.4 +-0.6 (18).
  - run slow (4-5 pairs each, single pairs differ by several ms, so only rough): p01 7.2, p14 4.3, p24 4.1, p32 3.8, p33 3.2, p35 3.1, p13 2.7, p23 2.6, p34 2.2, p17 1.5, p11 0.75.
  - So p01 is NOT free although it is never in the chain: it takes SPUs from p32, p14, p23, p17.
  - p14 costs less than its chain value; why is not known.
- match2 (mean 63.6) and slow2 (middle 60.3) are slower than the others: during match2 my own 8-job build ran, others may have built too. Use match1 for absolute numbers, slow2 only for differences.
- The unchanged program (runs/plain) gives 47-56 a picture, the instrumented one with everything off 51-60 (runs/slow, half of its pictures slowed on purpose; before the slowing 51), cap1 47-56. No cost seen, but the spread would hide 1-2 ms.

### SPU5
- Priorities read from SPURS memory in a match: post-processing queue 5 on SPU0-5, other job queues SPU0-4 only (one of them SPU0-3), sound 1 on SPU5 only (1 = most urgent). So SPU5 may do post-processing, but only when the sound lets go.
- It hardly does: match1 0 ms of jobs in 16 of 22 pictures. The sound (38_elf_E97200, event mask 2 = list stall) held it from 60 to 798 ms of the recording without working.
- 4 pictures with over 15 ms of jobs on SPU5: mean 50.15; the 18 others 53.02. Small sample, one of the four took 54.25. Best case by arithmetic: 1/6 of the parallel stages, about 5-6.
- Not known: whether the console's SPU5 is held the same way (then it is the game's design) or our wait misses something. That is in spu_threads.cpp / the sound programs.
- TMX_SPUS=8 (8 SPUs for SPURS) does not work: stopped at 137 s, before the match ("SPU7 ... transfer of 40 bytes between 28500 and 0_80EA7FF8, which the console refuses (at 5B04)", in 03_elf_D74800), and its menu pictures were 48-63 instead of 42-51.

### Polling hand-overs
- End of p34 to start of 00: mean 0.28 (max 0.55). End of 00 to the graphics thread going on: mean 0.70 (max 0.98). Together about 1.0 a picture.
- Cause: PPU threads poll with usleep; one round takes about 0.6 whatever the game asks for (usleep(40) at 6883B0: 0.58; the poll at 4EE634-4EE664, usleep(150): 0.6). sleep_micros uses a high-resolution timer, which does not go below about 0.5.

## 3. What limits the frame rate besides speed
- Cap: renderer object +0x254 = vertical syncs per picture (2 in the match, read in the running game). 688350 queues a user command and a flip that waits for label 0x40; the handlers 6893C0 (user command) and 6892B8 (vertical sync) free it when the time since the last flip is over n/60 s minus a margin (constants 0.001 and 0.01). It is a minimum time, not a step: a late picture is shown at once, so 50 ms does not become 66.
- The patch 0x65DBAC = 0x90C30254 stores 0 there: plain flip without this wait. From the code only, not run.
- Game time is real time: dt 17DFD88 was 0.0684 s in a slow picture, no fixed step (-1), largest step 0.133. Read in the running game.
- Not safe above 30 fps: 17DFE88 = dt*60 is held between 2 and 8 (constants at 4EF024 = 2, 4EF020 = 8) and summed in 17DFE64 (47 places, animations and effects) and used by the fade at 5737B4. At 60 fps these would run twice as fast. A 60 mode must lower 4EF024 to 1 or less.
- To look at: picture counter 17DFE60 (89 places, most in 37F794-3BFF30); usleep(1000) in the main loop at 65F19C (1.36 a picture measured); constants of 1/30 (many are only a lower limit for a time).
- Not checked: Havok's step, network, replays, anything at a real 60 fps.
- 60 fps needs 16.7: today's graphics thread (13-15) and main thread (13.5) would just fit, the SPU stages (about 40) would have to shrink to a third or be overlapped between pictures.

## 4. Tools
- tools/scan/frame.py FILE [--pictures FIRST:COUNT] [--chrome OUT.json] [--selftest]: reads a timeline, prints chain, work, idle, writes a Chrome trace. Self-test 8 of 8. The chain is found by a rule (what ended last before this moment), not from real dependencies: in pictures with odd overlaps it can name the wrong stage (match2 picture 5).
- Permanent form, ready to merge: F/perm/watch.h, F/perm/watch.cpp (new files for runtime/src) and F/perm/apply.py SRC DST, which makes the edits in rt.h, main.cpp, threads.cpp, gcm.cpp, spu_threads.cpp, spu_run.cpp and stops if a place is not found exactly once. TMX_TIMELINE=file, TMX_TIMELINE_AT=from,seconds; TMX_JOBS=folder, TMX_JOBS_AT=from,seconds,number[,pictures];...
  Tested: built, 52 s menu run, 20 pictures recorded and read, 36 jobs recorded and replayed with 0 different. Not run in a match in this reduced form.
- Experiments (TMX_SLOW, TMX_SPUS, TMX_PEEK) are only in F/keep with F/patch.py.

## 5. What I would do first
1. Faster p14, p23, p34, p13, p17, p24, p33 and also p01 (it takes SPU time from the chain).
2. Find out why the sound holds SPU5 (up to about 5).
3. Replace the two polling hand-overs by real wake-ups (about 1.0).
4. Start stages of the next picture earlier: the SPUs are without a job about 13 of 52.
