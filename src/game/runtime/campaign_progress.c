/* A campaign's licences and missions (src/hal/campaign/progress_play.cpp asks): their results are the save's own race
 * records, read here as the menus read them. */
extern char *D_00622F4C;
long long func_00447C50(const char *race);          /* a race's id, -1 without a row */
unsigned *func_00430D20(void *records, const char *race);

/* the record word of `label`; 0xFFF0 (never run) without one */
unsigned gt4_campaign_unit(const char *label)
{
    const unsigned *word = D_00622F4C && label && func_00447C50(label) != -1 ? func_00430D20(D_00622F4C + 0x13E28, label) : 0;
    return word ? *word : 0xFFF0;
}
