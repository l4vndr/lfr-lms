#include "songs.h"

/* ================= Note Frequencies ================= */
/* Guitar-friendly range, buzzer-safe */

#define NOTE_G3 196
#define NOTE_A3 220
#define NOTE_B3 247
#define NOTE_C4 262
#define NOTE_D4 294
#define NOTE_E4 330
#define NOTE_F4 349

/* ================= Dil Na Diya ================= */
/* Guitar lead → buzzer conversion */
/* Tempo approx 90–100 BPM */

/* ---- Line 1 ----
   "Dil na liya dil na diya"
   B |--5-5-5-5--5-5-5-5--5-5-5-6-5---------5-5
   G |----------------------------------7-5---------7
*/
const note_t dil_na_diya_line1[] = {
    {NOTE_E4, 200}, {NOTE_E4, 200}, {NOTE_E4, 100}, {NOTE_E4, 200},
    {NOTE_E4, 200}, {NOTE_E4, 200}, {NOTE_E4, 100}, {NOTE_E4, 200},

    {NOTE_E4, 200}, {NOTE_E4, 200}, {NOTE_E4, 200}, {NOTE_F4, 200},
    {NOTE_E4, 400},

    {NOTE_D4, 200}, {NOTE_C4, 400}, 
};

const int dil_na_diya_line1_len = sizeof(dil_na_diya_line1) / sizeof(note_t);

/* ---- Line 2 ----
   "Aake duniya mein bhi agar"
   B |---------6-5------------5
   G |---------------7------------7-5--4-4-4-5-4
   D |--7-7--------------5--------------------------7-5---------7
*/
const note_t dil_na_diya_line2[] = {
    {NOTE_A3, 200}, {NOTE_A3, 200}, {NOTE_F4, 200}, {NOTE_E4, 400},

    {NOTE_G3, 200}, {NOTE_D4, 200}, {NOTE_C4, 200},

    {NOTE_B3, 200}, {NOTE_B3, 200}, {NOTE_B3, 200}, {NOTE_C4, 200},
    {NOTE_B3, 400},

    {NOTE_A3, 200}, {NOTE_G3, 400}, {NOTE_A3, 400},
};

const int dil_na_diya_line2_len = sizeof(dil_na_diya_line2) / sizeof(note_t);
