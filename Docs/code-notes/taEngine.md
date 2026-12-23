# taEngine

## 1. Roles
`ta_role_kinds()` says what each role plays. Riser passes its input through and adds the noise. Mix plays every kind: it cuts below 180 Hz where
Kick, Bass or Low End go out, and stutters where a snare would roll. Percussion only stutters and stops: for hats and the like beside a snare that
rolls on its own track. A program using the engine directly can give it; the plug-in's list does not have it.

## 2. Kinds
`clash()` keeps apart kinds that do the same thing or silence each other: kick or bass out with the low end out, a roll with a stutter, either
with the full stop.

## 3. The plan
A phrase's number and the settings give its fill, through a hash, so every copy gets the same answer. The leading kind comes from a shuffled
round of all the kinds that are on; a round never starts with the last of the one before, so no kind leads twice running and each has its turn. The
other layers are drawn freely.

The number is the phrase's place in the song plus the times the song has jumped back since it started. A loop of one phrase therefore has a new
fill each time round, and every copy sees the same jumps.

## 4. The clock
The host gives a position for each block, and it may be rounded. Up to two samples of difference are ignored, so that a repeat does not skip a sample
at every block. The position used is a hundredth of a sample late, so that a rounding error cannot put a bar line a sample late.

## 5. The last good hit
A hit is a jump in level above 1 kHz, so a kick on the same track does not win over the snare. It is kept if it is at least 60% as loud as the one
held, whose level fades by a tenth with each hit. Nothing new is kept while a fill plays.

## 6. Repeats
`repeat_at()` depends only on how far into the fill the song is, so a jump cannot leave a roll out of step. Eighths for the first half (sixteenths in a fill
shorter than two beats), twice as fast to three quarters, then twice again. A stutter records its first slice as it passes; if the song jumps into the middle
of a fill there is no slice, and the part plays as it is.

## 7. Drops
Silence on a track of its own. On a drum bus or a mix, four poles of high-pass at 180 Hz, so hats and voices stay.

## 8. The echo
Repeats change sides and lose a little top and bottom each time. It is fed the fill's last beat, or the beat before the silence if the fill ends in
a full stop.
