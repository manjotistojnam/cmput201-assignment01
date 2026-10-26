# Arc Card Analyzer

CMPUT 201 Assignment 1.

Reads a rider's Arc Card tap history and the Simplemonton route schedules,
reconstructs each journey, and writes a chronological summary to `output.txt`.

## Run

```
gcc -Wall -Werror -std=c99 -o a.out src/assg.c
./a.out list_file.txt FS_Testcases/1-1-input.txt
```

`list_file.txt` was made with `ls simplified_schedules/*.txt > list_file.txt`.

## How it works

Schedules load into parallel arrays. Route direction comes from the filename,
not the file contents.

Taps are read in file order, then walked backwards so the oldest is processed
first. Entries and exits pair first in, first out. Each pair is matched to the
route containing both stops.

Ambiguous pairs prompt on stdout. Missing exits are predicted from past trips
from the same stop in the same hour, and tagged `,Guessed`.

## Output

```
5 W,96_Street_&_Jasper_Avenue,Westmount_Transit_Centre,2026-04-30T00:58:00,2026-04-30T01:18:00,0:20:00
```

Oldest first, no header. Errors go to stdout, never into the file.

## Limitation

`to_minutes` treats every month as 31 days, so a trip crossing a month boundary
at midnight reports an extra day. Same-month midnight crossings are correct.
