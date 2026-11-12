/* libio (GNU iostream library, gcc 2000-10-03 snapshot): filebuf::overflow.
 * licence: libio (GPLv2 with the libio special exception, see THIRD_PARTY.md) */
extern "C" int _IO_file_overflow(int, int);

extern "C" int filebuf__virtual_01(int gt4_p0 = 0, int gt4_p1 = 0)
{
    return _IO_file_overflow(gt4_p0, gt4_p1);
}
