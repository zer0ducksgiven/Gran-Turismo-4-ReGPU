/* One turn of the menus' event loop (func_00251CE8, the thread that runs the page scripts): the context's own
 * callback.
 * GT4 port: co-op ends the menus from here, as the scripts do (runtime/coop_menu.c). */
typedef void (*FnPtr)(void *);

struct Obj {
    char pad[0xD8];
    FnPtr unkD8;
};

extern "C" void gt4_coop_menu_end(void *context);

extern "C" void func_00251EC8(Obj *arg0) {
    gt4_coop_menu_end(arg0);
    FnPtr temp_v0 = arg0->unkD8;
    if (temp_v0 != 0) {
        temp_v0(arg0);
    }
}
