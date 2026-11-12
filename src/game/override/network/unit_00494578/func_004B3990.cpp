/* GT4 port: the upstream source declares the callee with one argument, which drops the key the
 * original passes through in $a1 untouched. */
extern "C" void func_004B3D38(int obj, unsigned key);

extern "C" void func_004B3990(int arg0, unsigned key)
{
    func_004B3D38(arg0 + 0x10, key);
}
