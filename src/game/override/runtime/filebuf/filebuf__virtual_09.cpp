/* libio (GNU iostream library, gcc 2000-10-03 snapshot): filebuf::setbuf.
 * licence: libio (GPLv2 with the libio special exception, see THIRD_PARTY.md) */
extern int _IO_file_setbuf(int, int, int);

int filebuf__virtual_09(int gt4_a0, int gt4_a1, int gt4_a2)
{
    return _IO_file_setbuf(gt4_a0, gt4_a1, gt4_a2);
}
