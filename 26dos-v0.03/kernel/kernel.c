typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned int   u32;
#define FILE_BUF       ((u8 *) 0x5000)
#define FILE_BUF_SIZE  8192
#define FAT_BUF        ((u8 *) 0xC800)
#define ROOT_BUF       ((u8 *) 0xDC00)
#define FAT_LBA        36
#define FAT_SECTORS    9
#define ROOT_LBA       54
#define ROOT_SECTORS   14
#define DATA_LBA       68
#define MAX_CLUSTER    2813
#define ROOT_ENTRIES   224
#define CLUSTER_BYTES  512
#define FAT12_FREE     0x000
#define FAT12_END      0xFFF
struct dirent {
    u8  name[11];
    u8  attr;
    u8  rsvd[10];
    u16 wtime;
    u16 wdate;
    u16 cluster;
    u32 size;
} __attribute__((packed));
#define ROOT       ((struct dirent *) ROOT_BUF)
#define ATTR_LABEL 0x08
#define ATTR_DIR   0x10
void put_char(u8 c);
int  get_key(void);
void clear_screen(void);
u8   cmos_read(u8 reg);
int  disk_read_chs(int cyl, int head, int sect, int count, void *buf);
int  disk_write_chs(int cyl, int head, int sect, int count, void *buf);
static void print(const char *s) { while (*s) put_char((u8) *s++); }
static void newline(void)        { put_char('\r'); put_char('\n'); }
static void print_int(u32 v)
{
    char b[11];
    int i = 0;
    if (v == 0) { put_char('0'); return; }
    while (v) { b[i++] = (char) ('0' + (v % 10)); v /= 10; }
    while (i) put_char((u8) b[--i]);
}
static int strcmp_(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a - *b;
}
static int strlen_(const char *s)
{
    int n = 0;
    while (*s++) n++;
    return n;
}
static void mcopy(u8 *dst, const u8 *src, int n)
{
    while (n--) *dst++ = *src++;
}
static void read_line(char *buf, int max)
{
    int n = 0;
    for (;;) {
        int c = get_key() & 0xFF;
        if (c == '\r') {
            newline();
            break;
        }
        if (c == 0x08) {
            if (n > 0) {
                n--;
                print("\b \b");
            }
            continue;
        }
        if (c < 32 || c > 126)
            continue;
        if (c >= 'a' && c <= 'z')
            c -= 32;
        if (n < max - 1) {
            buf[n++] = (char) c;
            put_char((u8) c);
        }
    }
    buf[n] = 0;
}
static int read_sectors(int lba, int count, void *buf)
{
    return disk_read_chs(lba / 36, (lba % 36) / 18, (lba % 18) + 1, count, buf);
}
static int write_sectors(int lba, int count, void *buf)
{
    return disk_write_chs(lba / 36, (lba % 36) / 18, (lba % 18) + 1, count, buf);
}
static int load_root(void) { return read_sectors(ROOT_LBA, ROOT_SECTORS, ROOT_BUF); }
static int save_root(void) { return write_sectors(ROOT_LBA, ROOT_SECTORS, ROOT_BUF); }
static int load_fat(void)  { return read_sectors(FAT_LBA, FAT_SECTORS, FAT_BUF); }
static int save_fat(void)
{
    if (write_sectors(FAT_LBA, FAT_SECTORS, FAT_BUF))
        return 1;
    return write_sectors(FAT_LBA + FAT_SECTORS, FAT_SECTORS, FAT_BUF);
}
static int get_fat(int cl)
{
    int off = cl + cl / 2;
    int v = FAT_BUF[off] | (FAT_BUF[off + 1] << 8);
    return (cl & 1) ? (v >> 4) : (v & 0xFFF);
}
static void set_fat(int cl, int val)
{
    int off = cl + cl / 2;
    if (cl & 1) {
        FAT_BUF[off]     = (u8) ((FAT_BUF[off] & 0x0F) | ((val << 4) & 0xF0));
        FAT_BUF[off + 1] = (u8) ((val >> 4) & 0xFF);
    } else {
        FAT_BUF[off]     = (u8) (val & 0xFF);
        FAT_BUF[off + 1] = (u8) ((FAT_BUF[off + 1] & 0xF0) | ((val >> 8) & 0x0F));
    }
}
static void free_chain(int start)
{
    int cl = start, guard = 0;
    while (cl >= 2 && cl < 0xFF8 && guard++ < 10000) {
        int next = get_fat(cl);
        set_fat(cl, FAT12_FREE);
        if (next < 2)
            break;
        cl = next;
    }
}
static int alloc_chain(int n)
{
    int first = -1, prev = -1, cl = 2;
    for (int k = 0; k < n; k++) {
        while (cl <= MAX_CLUSTER && get_fat(cl) != FAT12_FREE)
            cl++;
        if (cl > MAX_CLUSTER) {
            if (first >= 0)
                free_chain(first);
            return -1;
        }
        if (prev < 0)
            first = cl;
        else
            set_fat(prev, cl);
        prev = cl;
        cl++;
    }
    set_fat(prev, FAT12_END);
    return first;
}
static u32 count_free_bytes(void)
{
    u32 n = 0;
    for (int cl = 2; cl <= MAX_CLUSTER; cl++)
        if (get_fat(cl) == FAT12_FREE)
            n++;
    return n * CLUSTER_BYTES;
}
static int print_name(const u8 *n)
{
    int i;
    for (i = 0; i < 8 && n[i] != ' '; i++)
        put_char(n[i]);
    int cnt = i;
    if (n[8] != ' ') {
        put_char('.');
        cnt++;
        for (i = 8; i < 11 && n[i] != ' '; i++)
            put_char(n[i]);
        cnt = 9 + (i - 8);
    }
    return cnt;
}
static int parse_name(const char *in, u8 *out)
{
    for (int j = 0; j < 11; j++)
        out[j] = ' ';
    const char *dot = 0;
    for (int i = 0; in[i]; i++) {
        if (in[i] == '.') {
            if (dot) return 1;
            dot = in + i;
        }
    }
    int main_len = dot ? (int) (dot - in) : (int) strlen_(in);
    int ext_len  = dot ? (int) strlen_(dot + 1) : 0;
    if (main_len < 1 || main_len > 8 || ext_len > 3)
        return 1;
    for (int i = 0; i < main_len; i++) {
        char c = in[i];
        if (c < 32 || c > 126 || c == '.' || c == '*' || c == '?' ||
            c == '/' || c == '\\' || c == ':')
            return 1;
        out[i] = (u8) c;
    }
    for (int i = 0; i < ext_len; i++) {
        char c = dot[1 + i];
        if (c < 32 || c > 126 || c == '.' || c == '*' || c == '?' ||
            c == '/' || c == '\\' || c == ':')
            return 1;
        out[8 + i] = (u8) c;
    }
    return 0;
}
static int same_name(const u8 *a, const u8 *b)
{
    for (int j = 0; j < 11; j++)
        if (a[j] != b[j])
            return 0;
    return 1;
}
static int is_protected(const u8 *n)
{
    static const u8 prot[3][11] = {
        { 'I','O',' ',' ',' ',' ',' ',' ','S','Y','S' },
        { 'M','S','D','O','S',' ',' ',' ','S','Y','S' },
        { 'C','O','M','M','A','N','D',' ','C','O','M' },
    };
    for (int i = 0; i < 3; i++)
        if (same_name(prot[i], n))
            return 1;
    return 0;
}
static int find_entry(const u8 *name)
{
    load_root();
    for (int i = 0; i < ROOT_ENTRIES; i++) {
        u8 c = ROOT[i].name[0];
        if (c == 0x00)
            break;
        if (c == 0xE5)
            continue;
        if (ROOT[i].attr & (ATTR_LABEL | ATTR_DIR))
            continue;
        if (same_name(ROOT[i].name, name))
            return i;
    }
    return -1;
}
static int free_slot(void)
{
    int i, e5 = -1;
    for (i = 0; i < ROOT_ENTRIES; i++) {
        u8 c = ROOT[i].name[0];
        if (c == 0xE5 && e5 < 0)
            e5 = i;
        if (c == 0x00)
            break;
    }
    if (e5 >= 0)
        return e5;
    return i < ROOT_ENTRIES ? i : -1;
}
static int read_file(int idx)
{
    u32 left = ROOT[idx].size;
    if (left > FILE_BUF_SIZE)
        return -1;
    int cl = ROOT[idx].cluster, pos = 0, guard = 0;
    while (left > 0 && cl >= 2 && cl < 0xFF8 && guard++ < 4096) {
        read_sectors(DATA_LBA + cl - 2, 1, FILE_BUF + pos);
        u32 chunk = left > CLUSTER_BYTES ? CLUSTER_BYTES : left;
        pos += (int) chunk;
        left -= chunk;
        cl = get_fat(cl);
    }
    return pos;
}
static int write_file_entry(const u8 *name11, u32 size)
{
    load_fat();
    load_root();
    int idx = find_entry(name11);
    if (idx >= 0) {
        free_chain(ROOT[idx].cluster);
    } else {
        idx = free_slot();
        if (idx < 0)
            return -1;
        for (int j = 0; j < 11; j++)
            ROOT[idx].name[j] = name11[j];
        ROOT[idx].attr  = 0x20;
        for (int j = 0; j < 10; j++)
            ROOT[idx].rsvd[j] = 0;
        ROOT[idx].wtime = 0;
        ROOT[idx].wdate = 0;
    }
    int n = (int) ((size + CLUSTER_BYTES - 1) / CLUSTER_BYTES);
    int first = 0;
    if (n > 0) {
        first = alloc_chain(n);
        if (first < 0)
            return -1;
    }
    for (int k = 0; k < n; k++)
        write_sectors(DATA_LBA + first + k - 2, 1, FILE_BUF + k * CLUSTER_BYTES);
    ROOT[idx].cluster = (u16) first;
    ROOT[idx].size = size;
    save_root();
    save_fat();
    return 0;
}
static void cmd_help(void)
{
    print("26DOS v0.03 commands:"); newline();
    print("  DIR            List files on drive A:"); newline();
    print("  TYPE file      Show the contents of a file"); newline();
    print("  COPY src dst   Copy a file"); newline();
    print("  REN old new    Rename a file (RENAME also works)"); newline();
    print("  DEL file       Delete a file (ERASE / RM also work)"); newline();
    print("  EDIT file      Line editor: /S saves, /Q quits"); newline();
    print("  CLS            Clear the screen"); newline();
    print("  VER            Show the version"); newline();
    print("  ECHO text      Print text"); newline();
    print("  DATE           Show the date"); newline();
    print("  TIME           Show the time"); newline();
    print("  PAUSE          Wait for a key press"); newline();
    print("  HELP           This list"); newline();
}
static void cmd_dir(void)
{
    load_fat();
    load_root();
    print(" Directory of A:\\"); newline();
    newline();
    int files = 0;
    u32 bytes = 0;
    for (int i = 0; i < ROOT_ENTRIES; i++) {
        u8 c = ROOT[i].name[0];
        if (c == 0x00)
            break;
        if (c == 0xE5)
            continue;
        if (ROOT[i].attr & (ATTR_LABEL | ATTR_DIR))
            continue;
        put_char(' ');
        int w = print_name(ROOT[i].name);
        while (w++ < 14)
            put_char(' ');
        print_int(ROOT[i].size);
        print(" bytes");
        newline();
        files++;
        bytes += ROOT[i].size;
    }
    newline();
    print("     ");
    print_int((u32) files);
    print(" File(s)  ");
    print_int(bytes);
    print(" bytes"); newline();
    print("     ");
    print_int(count_free_bytes());
    print(" bytes free"); newline();
}
static void cmd_type(char *arg)
{
    u8 name[11];
    char *tok = arg;
    if (!tok || parse_name(tok, name)) {
        print("Usage: TYPE file"); newline();
        return;
    }
    load_fat();
    int idx = find_entry(name);
    if (idx < 0) {
        print("File not found"); newline();
        return;
    }
    u32 left = ROOT[idx].size;
    int cl = ROOT[idx].cluster, guard = 0;
    while (left > 0 && cl >= 2 && cl < 0xFF8 && guard++ < 4096) {
        read_sectors(DATA_LBA + cl - 2, 1, FILE_BUF);
        u32 chunk = left > CLUSTER_BYTES ? CLUSTER_BYTES : left;
        for (u32 i = 0; i < chunk; i++) {
            u8 ch = FILE_BUF[i];
            if (ch != '\r')
                put_char(ch);
        }
        left -= chunk;
        cl = get_fat(cl);
    }
    newline();
}
static void del_file(char *arg)
{
    u8 name[11];
    char *tok = arg;
    if (!tok || parse_name(tok, name)) {
        print("Usage: DEL file"); newline();
        return;
    }
    if (is_protected(name)) {
        print("Access denied"); newline();
        return;
    }
    load_fat();
    int idx = find_entry(name);
    if (idx < 0) {
        print("File not found"); newline();
        return;
    }
    free_chain(ROOT[idx].cluster);
    ROOT[idx].name[0] = 0xE5;
    save_root();
    save_fat();
    print("File deleted"); newline();
}
static void cmd_copy(char *arg)
{
    char *p = arg;
    char *src = p;
    u8 n1[11], n2[11];
    if (!src) {
        print("Usage: COPY source destination"); newline();
        return;
    }
    while (*p && *p != ' ') p++;
    char *dst = 0;
    if (*p) { *p++ = 0; while (*p == ' ') p++; dst = p; }
    if (!dst || parse_name(src, n1) || parse_name(dst, n2)) {
        print("Usage: COPY source destination"); newline();
        return;
    }
    if (same_name(n1, n2)) {
        print("File cannot be copied onto itself"); newline();
        return;
    }
    load_fat();
    int si = find_entry(n1);
    if (si < 0) {
        print("File not found"); newline();
        return;
    }
    int nbytes = read_file(si);
    if (nbytes < 0) {
        print("File too large (max 8192 bytes)"); newline();
        return;
    }
    if (write_file_entry(n2, (u32) nbytes)) {
        print("Disk or directory full"); newline();
        return;
    }
    print("        1 file(s) copied"); newline();
}
static void cmd_ren(char *arg)
{
    char *p = arg;
    char *src = p;
    u8 n1[11], n2[11];
    if (!src) {
        print("Usage: REN oldname newname"); newline();
        return;
    }
    while (*p && *p != ' ') p++;
    char *dst = 0;
    if (*p) { *p++ = 0; while (*p == ' ') p++; dst = p; }
    if (!dst || parse_name(src, n1) || parse_name(dst, n2)) {
        print("Usage: REN oldname newname"); newline();
        return;
    }
    if (same_name(n1, n2)) {
        print("File cannot be renamed to itself"); newline();
        return;
    }
    load_root();
    int oi = find_entry(n1);
    if (oi < 0) {
        print("File not found"); newline();
        return;
    }
    if (find_entry(n2) >= 0) {
        print("Duplicate file name"); newline();
        return;
    }
    mcopy(ROOT[oi].name, n2, 11);
    save_root();
    print("File renamed"); newline();
}
static void cmd_edit(char *arg)
{
    u8 name[11];
    char *tok = arg;
    if (!tok || parse_name(tok, name)) {
        print("Usage: EDIT file"); newline();
        return;
    }
    load_fat();
    int idx = find_entry(name);
    u32 used = 0;
    if (idx >= 0) {
        int n = read_file(idx);
        if (n < 0) {
            print("File too large for editor (max 8192 bytes)"); newline();
            return;
        }
        used = (u32) n;
        print("Loaded ");
        print_int(used);
        print(" bytes");
        newline();
    } else {
        print("New file"); newline();
    }
    print("Type lines. ENTER ends a line. /S saves and exits, /Q quits."); newline();
    char line[128];
    for (;;) {
        read_line(line, (int) sizeof(line));
        if (line[0] == '/' && line[1] == 'S' && line[2] == 0) {
            if (write_file_entry(name, used)) {
                print("Disk or directory full"); newline();
            } else {
                print("Saved ");
                print_name(name);
                print(" (");
                print_int(used);
                print(" bytes)");
                newline();
            }
            return;
        }
        if (line[0] == '/' && line[1] == 'Q' && line[2] == 0)
            return;
        int len = strlen_(line);
        if (used + (u32) len + 2 > FILE_BUF_SIZE) {
            print("Buffer full"); newline();
            continue;
        }
        mcopy(FILE_BUF + used, (const u8 *) line, len);
        used += (u32) len;
        FILE_BUF[used++] = '\r';
        FILE_BUF[used++] = '\n';
    }
}
static void cmd_cls(void)
{
    clear_screen();
}
static void cmd_ver(void)
{
    print("26DOS Version 0.03"); newline();
    print("FAT12 kernel for a 1.44MB floppy"); newline();
}
static void cmd_echo(const char *rest)
{
    if (*rest == 0)
        print("ECHO is on");
    else
        print(rest);
    newline();
}
static u8 from_bcd(u8 v)
{
    return (u8) ((v >> 4) * 10 + (v & 0x0F));
}
static void cmd_date(void)
{
    static const char *days[7] =
        { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
    int wd = from_bcd(cmos_read(0x06)) - 1;
    if (wd < 0 || wd > 6)
        wd = 0;
    int cent = from_bcd(cmos_read(0x32));
    int year = from_bcd(cmos_read(0x09));
    print("Current date is ");
    print(days[wd]);
    print(" ");
    print_int((u32) from_bcd(cmos_read(0x08)));
    print("/");
    print_int((u32) from_bcd(cmos_read(0x07)));
    print("/");
    print_int((u32) (cent * 100 + year));
    newline();
}
static void cmd_time(void)
{
    print("Current time is ");
    print_int((u32) from_bcd(cmos_read(0x04)));
    print(":");
    print_int((u32) from_bcd(cmos_read(0x02)));
    print(":");
    print_int((u32) from_bcd(cmos_read(0x00)));
    newline();
}
static void cmd_pause(void)
{
    print("Press any key to continue . . . ");
    get_key();
    newline();
}
static char *next_tok(char **p)
{
    char *s = *p;
    while (*s == ' ')
        s++;
    if (*s == 0) {
        *p = s;
        return 0;
    }
    char *start = s;
    while (*s && *s != ' ')
        s++;
    if (*s)
        *s++ = 0;
    *p = s;
    return start;
}
void kernel_main(void)
{
    char line[96];
    clear_screen();
    print("26DOS v0.03"); newline();
    print("A hobby operating system on a floppy - 2026"); newline();
    newline();
    print("Type HELP for a list of commands."); newline();
    newline();
    for (;;) {
        print("26>");
        read_line(line, (int) sizeof(line));
        char *p = line;
        char *cmd = next_tok(&p);
        if (!cmd)
            continue;
        if (!strcmp_(cmd, "HELP"))       cmd_help();
        else if (!strcmp_(cmd, "DIR"))   cmd_dir();
        else if (!strcmp_(cmd, "TYPE"))  cmd_type(next_tok(&p));
        else if (!strcmp_(cmd, "DEL") ||
                 !strcmp_(cmd, "ERASE") ||
                 !strcmp_(cmd, "RM"))    del_file(next_tok(&p));
        else if (!strcmp_(cmd, "COPY"))  cmd_copy(p);
        else if (!strcmp_(cmd, "REN") ||
                 !strcmp_(cmd, "RENAME")) cmd_ren(p);
        else if (!strcmp_(cmd, "EDIT"))  cmd_edit(next_tok(&p));
        else if (!strcmp_(cmd, "CLS"))   cmd_cls();
        else if (!strcmp_(cmd, "VER"))   cmd_ver();
        else if (!strcmp_(cmd, "ECHO"))  cmd_echo(*p == ' ' ? p + 1 : p);
        else if (!strcmp_(cmd, "DATE"))  cmd_date();
        else if (!strcmp_(cmd, "TIME"))  cmd_time();
        else if (!strcmp_(cmd, "PAUSE")) cmd_pause();
        else {
            print("Bad command or file name"); newline();
        }
    }
}