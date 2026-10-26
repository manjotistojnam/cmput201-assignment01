/* =======================================================================
 * CMPUT 201 - Assignment 1
 * Arc Card Analyzer
 *
 * Reads a rider's Arc Card tap history together with the Simplemonton route
 * schedules, reconstructs each journey, and writes a chronological summary to
 * output.txt.
 *
 * Usage: ./a.out <list file> <input file>
 *
 * ----------------------------------------------------------------------------
 * DECLARATION OF AI ASSISTANCE
 *
 * Parts of this program were produced with assistance from Anthropic's AI
 * assistant "Claude", prompted by Manjot on 2026-10-20. Individual functions
 * are annotated below to indicate only the approach and structure, came from that source. Functions with no annotation
 * were written without AI assistance.
 * =========================================================================
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define MAX_ROUTES 221
#define MAX_STOPS  100
#define MAX_TAPS   1000
#define MAX_TRIPS  500
#define NAME_LEN   64

/* ----------------------------------------------------------------------------
 * Three groups of arrays. Within each group a shared index ties the entries
 * together: everything at position i describes the same route / tap / trip.
 * ----------------------------------------------------------------------------
 */

/* schedules: one slot per route file in simplified_schedules/ */
char route_id[MAX_ROUTES][8];
char direction[MAX_ROUTES];
int  stop_ids[MAX_ROUTES][MAX_STOPS];
char stop_names[MAX_ROUTES][MAX_STOPS][NAME_LEN];
int  num_stops[MAX_ROUTES];
int  num_routes = 0;

/* taps: one slot per record in the input file, stored in file order */
int  tap_month[MAX_TAPS], tap_day[MAX_TAPS], tap_year[MAX_TAPS];
int  tap_hour[MAX_TAPS],  tap_min[MAX_TAPS];
char tap_type[MAX_TAPS];
int  tap_stop[MAX_TAPS];
int  num_taps = 0;

/*trips: one slot per reconstructed journey, built chronologically*/
char trip_route[MAX_TRIPS][8];
char trip_dir[MAX_TRIPS];
int  trip_entry_stop[MAX_TRIPS], trip_exit_stop[MAX_TRIPS];
int  trip_e_month[MAX_TRIPS], trip_e_day[MAX_TRIPS], trip_e_year[MAX_TRIPS];
int  trip_e_hour[MAX_TRIPS],  trip_e_min[MAX_TRIPS];
int  trip_x_month[MAX_TRIPS], trip_x_day[MAX_TRIPS], trip_x_year[MAX_TRIPS];
int  trip_x_hour[MAX_TRIPS],  trip_x_min[MAX_TRIPS];
int  trip_guessed[MAX_TRIPS];
int  num_trips = 0;


/* ----------------------------------------------------------------------------
 * extract_route_info
 *
 * Pulls the route ID and direction letter out of a schedule file's path.
 * The schedule file itself never states its direction, so the filename is the
 * only source for it.
 *
 *   "simplified_schedules/route_110X_EB.txt"  ->  route_id "110X", direction 'E'
 * ----------------------------------------------------------------------------
 */
void extract_route_info(char path[], int index) {
    int start = 0;
    int i;
    /* walk the whole path; the last '/' marks where the filename begins */
    for(i = 0; path[i]!= '\0'; i ++){
       if(path[i]=='/'){
        start = i +1;
       }
    }
    start = start + 6;          /* skip over the literal "route_" */
    int j=0;
    /* copy characters into route_id until the underscore before the direction */
    while(path[start]!='_'){
        route_id[index][j]= path[start];
        j++;
        start++;
    }
    route_id[index][j]='\0';    /* terminate the string */
    start++;                    /* step past that underscore */
    direction[index]= path[start];
}


/* ----------------------------------------------------------------------
 * parse_schedule_file
 *
 * Opens one schedule file and loads its stops into slot `index`.
 *
 *   101 Abbottsfield, 32 Stops      <- header: route number, name, stop count
 *   1407,Stadium_TC_on_111_Avenue   <- one line per stop
 *
 * The route name on the header line is never used in any output so it is read
 * into a throwaway variable and discarded.
 * ----------------------------------------------------------------------------
 */
void parse_schedule_file(char path[], int index) {
    FILE *fp;
    char line[256];
    char junk[32], junkk[64];   /* catch the route number and name, both unused */
    int count;
    int i;

    fp = fopen(path, "r");
    if(fp == NULL){printf("Could not open %s\n", path);
    exit(1);}

    /* header line gives the number of stops on this route */
    fgets(line, sizeof(line), fp);
    sscanf(line, "%s %s %d", junk, junkk, &count);
    num_stops[index]= count;

    /* each remaining line is "stop_id,stop_name" */
    for(i = 0; i <count; i++){
        fgets(line, sizeof(line), fp);
        sscanf(line, "%d,%s", &stop_ids[index][i], stop_names[index][i]);
    }
    fclose(fp);
}


/* ----------------------------------------------------------------------------
 * load_schedules
 *
 * Driver for the two functions above. Reads list_file.txt, which names all 221
 * schedule files, and loads each one into the next free slot.
 *
 * num_routes doubles as the slot counter: it is always "how many are loaded",
 * which is also "the next empty index". It is incremented only after both
 * functions have written to that slot.
 * ----------------------------------------------------------------------------
 */
void load_schedules(char list_path[])
{
    FILE *fp;
    char line[256];
    fp = fopen(list_path, "r");
    if(fp == NULL){printf("Could not open %s\n", list_path);
    exit(1);}

    while(fgets(line, sizeof(line), fp)!= NULL){
        /* fgets keeps the '\n'; left in place every fopen below would fail */
        line[strcspn(line, "\n")] = '\0';
        extract_route_info(line, num_routes);
        parse_schedule_file(line, num_routes);
        num_routes++;
    }
    fclose(fp);
}


/* ----------------------------------------------------------------------------
 * route_has_stops
 *
 * The loop is bounded by num_stops[route_index] rather than MAX_STOPS, since
 * the slots beyond the real count were never filled.
 * ----------------------------------------------------------------------------
 */
int route_has_stops(int route_index, int stop_id){
    int j =0;
    for(j=0;j<num_stops[route_index];j++){
        if(stop_ids[route_index][j]== stop_id) return 1;
    }
    return 0;
}


/* ----------------------------------------------------------------------------
  find_stop_names

 Searches every route for stop_id and copies its name into out_name.
  Returns 1 if found, 0 if the stop appears in no schedule at all, which is how
  an invalid stop ID is detected.
 
  out_name is a buffer supplied by the caller. Writing into it is how a string
  is handed back without returning a pointer.
  ----------------------------------------------------------------------------
 */
int find_stop_names(int stop_id, char out_name[]){
    int i = 0;
    int j =0;
    for(i=0; i < num_routes; i++){
        for(j=0; j < num_stops[i]; j++){
           if(stop_ids[i][j] == stop_id){
            strcpy(out_name, stop_names[i][j]);
            return 1;        /* same stop recurs on other routes; stop here */
           }
        }
    }
    return 0;
}


/* ----------------------------------------------------------------------------
 * find_matching_routes
 
 Collects every route that contains both the entry and the exit stop, storing
  their indexes into matches[] and returning the count.
 
  0   no route serves both stops
  1   unambiguous, use matches[0]
  2+  ambiguous, the user has to choose
 
  matches[] is declared by the caller with room for 14, the largest number of
  routes any single stop belongs to in the provided dataset.
 * ----------------------------------------------------------------------------
 */
int find_matching_routes(int entry, int exit, int matches[]) {
    int i;
    int count = 0;

    for (i = 0; i < num_routes; i++) {
        if(route_has_stops(i, entry) &&route_has_stops(i, exit)){
            matches[count]=i;
            count++;
        }

    }

    return count;
}


/* ----------------------------------------------------------------------------
 * to_24_hour
 *
 * Converts a 12-hour clock reading to 24-hour.
 * The two noon/midnight cases are the whole point; a plain "if PM add 12" turns
 * 12 PM into 24 and leaves 12 AM at 12, both wrong.
 *
 * Only the first character of ampm is tested, since the field is always exactly
 * "AM" or "PM".
 * ----------------------------------------------------------------------------
 */
int to_24_hour(int hour12, char ampm[]) {
    if(ampm[0]=='P'){
        if(hour12 == 12){
            return 12;          /* noon stays 12 */
        }
        hour12 = hour12 + 12;
    }
    if(ampm[0]=='A'){
        if(hour12==12){
            return 0;           /* midnight becomes 0 */
        }
    }
    return hour12;
}


/* ----------------------------------------------------------------------------
 * parse_tap_line
 *
 * Splits one tap record into its fields and stores it at `index`.
 * Returns 1 for a well-formed line, 0 for a corrupt one.
 *
 *   05-01-2026,01:07 PM,E,2231    normal record, 8 fields parse
 *   12-13-2024,05:38 PM,M,        missing tap, blank stop, only 7 fields parse
 *
 * The literal '-' ':' and ',' characters in the format string do the validating:
 * a line of the wrong shape stops matching and sscanf returns a smaller count.
 *
 * "%2s" caps the am/pm field at two characters. A plain "%s" would read to the
 * next whitespace and swallow the rest of the line.
 *
 * A blank stop is recorded as -1, a value no real stop ID can take, so
 * build_trips can recognise it later.
 *
 * ----------------------------------------------------------------------------
 */
int parse_tap_line(char line[], int index) {
    int mo, d, y, h, mi, stop;
    char ampm[8];
    char type;
    int n;

    n = sscanf(line, "%d-%d-%d,%d:%d %2s,%c,%d",
               &mo, &d, &y, &h, &mi, ampm, &type, &stop);

    /* 7 fields is valid only for a missing-tap record with a blank stop */
    if(n ==7 && type == 'M'){
        stop = -1;
    } else if(n!=8)return 0 ;
    if(type!= 'M' && type!= 'E' && type!= 'X') return 0;
    tap_month[index] = mo;
    tap_day[index]   = d;
    tap_year[index]  = y;
    tap_hour[index]  = to_24_hour(h, ampm);   /* store 24-hour from here on */

    tap_min[index]   = mi;
    tap_type[index]  = type;
    tap_stop[index]  = stop;

    return 1;
}


/* ----------------------------------------------------------------------------
 * load_taps
 *
 * Reads the whole tap file into the tap arrays, in file order (newest first).
 * The first line is a record count, then that many records follow.
 *
 * num_taps advances only when a line parsed successfully, so a corrupt line
 * leaves no hole in the arrays for later stages to trip over.
 * ----------------------------------------------------------------------------
 */
int load_taps(char tap_path[]) {
    FILE *fp;
    char line[256];
    int count;
    int i;

    fp = fopen(tap_path, "r");
    if (fp == NULL) {
        printf("Could not open %s\n", tap_path);
        exit(1);
    }

    /* first line is the number of records that follow */
    fgets(line, sizeof(line), fp);
    sscanf(line, "%d", &count);

    for (i = 0; i < count; i++) {
        fgets(line, sizeof(line), fp);
        if(parse_tap_line(line, num_taps)){
            num_taps++;
        }else printf("Invalid data format\n");

    }

    fclose(fp);
    return num_taps;
}


/* ----------------------------------------------------------------------------
 * to_minutes
 *
 * Flattens a date and time into a single running minute count so that two
 * timestamps can be subtracted directly. Each unit is multiplied by how many of
 * the next smallest unit fit inside it, the same way place value works.
 *
 * Every month is treated as 31 days. That is not a real calendar, but the value
 * still increases correctly from one day to the next, which is what a trip
 * crossing midnight needs.
 * ----------------------------------------------------------------------------
 */
int to_minutes(int year, int month, int day, int hour, int minute) {
    return ((year * 12 + month) * 31 + day) * 24 * 60 + hour * 60 + minute;
}


/* ----------------------------------------------------------------------------
 * make_iso
 *
 * Builds an ISO 8601 timestamp
 *
 *2026, 4, 30, 0, 58  ->  "2026-04-30T00:58:00"
 *
 * The input file writes dates month-first; the output writes them year-first.
 * Seconds are always 00 because the input never carries them.
 * ----------------------------------------------------------------------------
 */
void make_iso(int y, int m, int d, int h, int mi, char out[]) {
    sprintf(out, "%04d-%02d-%02dT%02d:%02d:00", y, m, d, h, mi);
}


/* ----------------------------------------------------------------------------
 * make_duration
 *
 * Produces the travel time of trip `index` as H:MM:SS.
 *
 * Both timestamps are flattened with to_minutes and subtracted. Integer
 * division gives whole hours, the remainder gives the leftover minutes.
 *
 * Hours are printed without padding and minutes with it, so 20 minutes reads
 * "0:20:00" and nine minutes reads "0:09:00".
 * ----------------------------------------------------------------------------
 */
void make_duration(int index, char out[]) {
    int start, end, total, hours, mins;

    start = to_minutes(trip_e_year[index], trip_e_month[index],
                       trip_e_day[index],  trip_e_hour[index],
                       trip_e_min[index]);

    end   = to_minutes(trip_x_year[index], trip_x_month[index],
                       trip_x_day[index],  trip_x_hour[index],
                       trip_x_min[index]);

    total = end - start;
    hours = total / 60;     /* whole hours */
    mins  = total % 60;     /* leftover minutes */

    sprintf(out, "%d:%02d:00", hours, mins);
}


/* ----------------------------------------------------------------------------
 * ask_user
 *
 * Handles an ambiguous trip. Prints the numbered list of candidate routes to
 * stdout, reads the rider's choice from stdin, and returns the chosen route's
 * index in the schedule arrays.
 *
 * The menu is numbered from 1 while matches[] is indexed from 0, hence the
 * subtraction on the return. The two guards after scanf keep a non-numeric or
 * out-of-range answer from indexing outside the array.
 * ----------------------------------------------------------------------------
 */
int ask_user(int entry, int exit, int matches[], int count) {
    char ename[NAME_LEN], xname[NAME_LEN];
    int k;
    int pick = 1;

    find_stop_names(entry, ename);
    find_stop_names(exit, xname);

    printf("Ambiguous trip detected:\n");
    printf("Entry: %d (%s)\n", entry, ename);
    printf("Exit: %d (%s)\n", exit, xname);
    printf("Possible routes:\n");

    for (k = 0; k < count; k++) {
        printf("%d. %s %c\n", k + 1, route_id[matches[k]], direction[matches[k]]);
    }

    printf("Select route (1-%d): \n", count);

    if (scanf("%d", &pick) != 1) {
        pick = 1;}
    if (pick < 1 || pick > count) {
        pick = 1;
    }

    return matches[pick - 1];   /* menu is 1-based, the array is 0-based */
}






/* ----------------------------------------------------------------------------
 * guess_exit
 *
 * Predicts where a rider got off when they failed to tap out.
 *
 * Trips already reconstructed are grouped into buckets by (entry stop, hour of
 * day). Within the matching bucket the most frequent exit stop wins; ties go to
 * the smaller stop ID. Returns -1 when there is no history to go on.
 *
 * Only trips built so far are considered, which is exactly why build_trips
 * walks the tap records in chronological order: a guess can only draw on
 * journeys that already happened.
 *
 * The outer loop finds the bucket members, and for each one the inner loop
 * counts how many bucket members share that same exit stop.
 *
 * The following function has code approach from Anthropic Claude
 * Prompted by Manjot on 2026-10-22
 * ----------------------------------------------------------------------------
 */
int guess_exit(int entry_stop, int entry_hour) {
    int i, j;
    int count;
    int best = -1;
    int best_count = 0;

    for (i = 0; i < num_trips; i++) {

        /* only trips from the same stop in the same hour */
        if (trip_entry_stop[i] != entry_stop) continue;
        if (trip_e_hour[i] != entry_hour) continue;

        /* how many bucket trips share this exit stop? */
        count = 0;
        for (j = 0; j < num_trips; j++) {
            if (trip_entry_stop[j] == entry_stop &&
                trip_e_hour[j] == entry_hour &&
                trip_exit_stop[j] == trip_exit_stop[i]) {
                count++;
            }
        }

        /* strictly better, or equal but with a smaller stop id */
        if (count > best_count ||
            (count == best_count && trip_exit_stop[i] < best)) {
            best_count = count;
            best = trip_exit_stop[i];
        }
    }

    return best;
}



/* ----------------------------------------------------------------------------
 * write_output
 *
 * Writes output.txt, one line per reconstructed trip:
 *
 *   <route> <dir>,<entry stop>,<exit stop>,<entry ISO>,<exit ISO>,<duration>[,Guessed]
 *
 * Stop names are not stored on the trip; they are looked up here. No header
 * line is written, and error messages never appear in this file.
 *
 * The structure of this function has ideas from Anthropic Claude "How should I
 * format and write each trip line to output.txt in C?"
 * Prompted by Manjot on 2026-10-25
 * ----------------------------------------------------------------------------
 */
void write_output(void) {
    FILE *fp;
    int i;
    char ename[NAME_LEN], xname[NAME_LEN];
    char eiso[32], xiso[32], dur[16];

    fp = fopen("output.txt", "w");
    if (fp == NULL) {
        printf("Could not open output.txt\n");
        exit(1);
    }

    for (i = 0; i < num_trips; i++) {
        /* stop IDs become stop names only at write time */
        find_stop_names(trip_entry_stop[i], ename);
        find_stop_names(trip_exit_stop[i], xname);

        make_iso(trip_e_year[i], trip_e_month[i], trip_e_day[i],
                 trip_e_hour[i], trip_e_min[i], eiso);

        make_iso(trip_x_year[i], trip_x_month[i], trip_x_day[i],
                 trip_x_hour[i], trip_x_min[i], xiso);

        make_duration(i, dur);

        fprintf(fp, "%s %c,%s,%s,%s,%s,%s",
                trip_route[i], trip_dir[i],
                ename, xname, eiso, xiso, dur);

        if (trip_guessed[i] == 1) {
            fprintf(fp, ",Guessed");
        }

        fprintf(fp, "\n");
    }

    fclose(fp);
}


/* ----------------------------------------------------------------------------
 * build_trips
 *
 * Turns the flat list of taps into a list of complete journeys.
 *
 * The input file is in reverse chronological order, so the loop runs backwards
 * to process the oldest record first. That order matters because guess_exit may
 * only use journeys that already happened.
 *
 * Each completed pair is then validated, matched to a route, and stored.
 * ----------------------------------------------------------------------------
 */
void build_trips(void) {
    int pending[MAX_TAPS];
    int pend_count = 0;
    int pend_head  = 0;
    int i, e;
    int entry_stop, exit_stop;
    int matches[14];
    int n, chosen;
    int guessed;
    char name[NAME_LEN];

    /* backwards through the taps = oldest first */
    for (i = num_taps - 1; i >= 0; i--) {

        /* an entry just joins the back of the waiting line */
        if (tap_type[i] == 'E') {
            pending[pend_count] = i;
            pend_count++;
            continue;
        }

        /* an exit with nobody waiting has nothing to pair with */
        if (pend_head >= pend_count) {
            continue;
        }

        /* take the oldest unmatched entry */
        e = pending[pend_head];
        pend_head++;
        guessed = 0;

        entry_stop = tap_stop[e];
        exit_stop  = tap_stop[i];

        /* missing tap: guess where they got off */
        if (exit_stop == -1) {
            exit_stop = guess_exit(entry_stop, tap_hour[e]);
            if (exit_stop == -1) {
                continue;        /* no history to guess from */
            }
            guessed = 1;
        }

        /* both stops have to exist somewhere in the schedules */
        if (find_stop_names(entry_stop, name) == 0 ||
            find_stop_names(exit_stop, name) == 0) {
            printf("Invalid stop ID\n");
            continue;
        }

        n = find_matching_routes(entry_stop, exit_stop, matches);

        if (n == 0) {
            continue;                    /* no route serves both stops */
        } else if (n == 1) {
            chosen = matches[0];         /* unambiguous */
        } else {
            chosen = ask_user(entry_stop, exit_stop, matches, n);
        }

        /* --- store the trip --- */
        strcpy(trip_route[num_trips], route_id[chosen]);
        trip_dir[num_trips]        = direction[chosen];
        trip_entry_stop[num_trips] = entry_stop;
        trip_exit_stop[num_trips]  = exit_stop;

        trip_e_month[num_trips] = tap_month[e];
        trip_e_day[num_trips]   = tap_day[e];
        trip_e_year[num_trips]  = tap_year[e];
        trip_e_hour[num_trips]  = tap_hour[e];
        trip_e_min[num_trips]   = tap_min[e];

        trip_x_month[num_trips] = tap_month[i];
        trip_x_day[num_trips]   = tap_day[i];
        trip_x_year[num_trips]  = tap_year[i];
        trip_x_hour[num_trips]  = tap_hour[i];
        trip_x_min[num_trips]   = tap_min[i];

        trip_guessed[num_trips] = guessed;
        num_trips++;
    }
}




/* ----------------------------------------------------------------------------
 * main
 *
 * argv[1] is the list of schedule files, argv[2] is the tap history.
 * Load the schedules, load the taps, reconstruct the trips, write the summary.
 * ----------------------------------------------------------------------------
 */
int main(int argc, char *argv[]) {
    if (argc < 3) {
        printf("Usage: ./a.out <list file> <input file>\n");
        return 1;
    }

    load_schedules(argv[1]);
    load_taps(argv[2]);
    build_trips();
    write_output();

    return 0;
}