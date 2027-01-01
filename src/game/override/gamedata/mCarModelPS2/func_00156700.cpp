/* A menu's car model takes the paint chosen. GT4 port: where the car is next drawn (gt4_paint_due,
 * mCarModelPS2__virtual_57). The patch is written over the model's palettes, which the last frame's display list
 * still points at: on the PS2 that list is long through, here it may be waiting, and the car was seen for a frame
 * in the new colour with the old one's light (red too dark after yellow, yellow too bright after red) */
struct Struct_00156700 {
    char pad[0x174];
    int unk174;
};
extern "C" void gt4_paint_later(void *model);

extern "C" void func_00156700(struct Struct_00156700 *arg0)
{
    if (arg0->unk174 == 0)
        return;
    gt4_paint_later(arg0);
}
