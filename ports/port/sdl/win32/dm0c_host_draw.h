/* Included before src/dc/dm0c_host_draw.c on Windows alone (CMakeLists.txt), as that file goes into netplay's id and is
   taken as it is. MUSIC's page has five rows here and four on Linux, which has no MODE: with five, EXIT is put at 398,
   and its capsule, 31 tall, ends at 413.5, over the help line's letters, which start at 413. Here it goes no lower than
   388: 11.5 under the last row's capsule and 9.5 over the letters. No other page's EXIT is that low (VIDEO's six rows
   put it at 385).
   host_exit's last argument tells its three places apart: "int sel" where it is made, "exit_sel" on the pages of rows,
   and "cur >= n" on a player's keys, the first and the last left alone. To be replaced by the same limit in
   host_exit_at at the next version, when both platforms are rebuilt */
#define host_exit( w, x, y, sel ) host_exit( w, x, y HOST_EXIT_##sel )
#define HOST_EXIT_int , int
#define HOST_EXIT_exit_sel > 388.0f ? 388.0f : ey, exit_sel
#define HOST_EXIT_cur , cur
