/* Where Runaway 3 keeps what the notebook needs (static data of RATOF.exe; found by comparing saves).
   - 0xc29a49: the inventory, one byte per object held (slot + 1), in the order shown, ended by 0;
   - 0xc85e10: the names of the objects of the part being played, 200 bytes a slot.
   There is no chapter number: the list of slots in use tells the part, and the objects held tell chapters 2 / 4 and 5 / 6 apart (at the very
   beginning of chapter 4, before anything of it is picked up, it is taken for chapter 2).  Names are compared in French, as in astuces/r3. */
#define R3_HELD ((const unsigned char*)0xc29a49)
#define R3_NAME(slot) ((const char*)(0xc85e10 + (slot) * 200))
static int r3_has_name(const char* name) {
    int i;
    for (i = 0; i < 40 && R3_HELD[i] && R3_HELD[i] <= 40; i++) if (!strncmp(R3_NAME(R3_HELD[i] - 1), name, 199)) return 1;
    return 0;
}
static int r3_holds_one(const char* const* list) { for (; *list; list++) if (r3_has_name(*list)) return 1; return 0; }
static int r3_chapter(void) {
    static const char* const four[] = { "BARRE DE FER", "PHOTOCOPIE", "KIT D'\311PILATION POST-MORTEM", "POMPE", "FORCEPS", "MENOTTES", "TUYAU", "BOL", "CADAVRE DE KURGAN", "STYLO D'ARTISTE", 0 };
    static const char* const six[] = { "BOUTEILLES DE JUS D'ORANGE", "FICELLE", "SYST\310ME DE COMMUNICATION RUDIMENTAIRE", 0 };
    static const char* const part[5][6] = { { "PIQUET", "CRIC", "SCIE CIRCULAIRE", "T\311L\311PHONE", "CL\311 DE VOITURE", 0 }, { "JETONS DE CASINO", "ENTONNOIR", "FLEUR IMAGINAIRE", "COUTEAU DE COMBAT", "MARQUEUR", 0 }, { "T\311L\311PHONE PORTABLE", "CORDE", "ARC", "BOTTE", "NOTE DE CHAPMAN", 0 }, { "BOUTEILLE DE JUS D'ORANGE", "SEAU", "FICELLE", "FER \300 REPASSER", "\311CHARPE", 0 }, { "CHALUMEAU", "CROCHET", "MARTEAU", "MALLETTE", "BILLETS", 0 } };      /* a few names of each part's list */
    int p, n, k, i, best = -1, most = 2;
    for (p = 0; p < 5; p++) {
        for (n = i = 0; part[p][i]; i++) for (k = 0; k < 40; k++) if (!strncmp(R3_NAME(k), part[p][i], 199)) { n++; break; }
        if (n > most) { most = n; best = p; }
    }
    switch (best) {
    case 0: return 1;
    case 1: return r3_holds_one(four) ? 4 : 2;
    case 2: return 3;
    case 3: return r3_holds_one(six) ? 6 : 5;
    case 4: return 6;
    }
    return 0;
}
static int r3_in_scene(void) { return r3_chapter() != 0; }
