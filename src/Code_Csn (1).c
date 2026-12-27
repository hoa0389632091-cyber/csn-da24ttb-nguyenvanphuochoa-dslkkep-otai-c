#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#ifdef _WIN32
#include <windows.h>
#endif

#define FILE_NAME "trucks_v2.txt"

typedef struct {
    char   code[12];    /* ma xe */
    char   plate[16];   /* bien so xe */
    char   brand[48];   /* hang san xuat */
    char   model[48];   /* dong xe */
    int    year;        /* nam san xuat */
    float  load;        /* tai trong (tan) */
    char   color[32];   /* mau xe */
    double value;       /* gia tri (trieu dong) */
    char   owner[80];   /* chu xe */
    char   status[32];  /* trang thai */
} Truck;

typedef struct Node {
    Truck data;
    struct Node *prev, *next;
} Node;

typedef struct {
    Node *head, *tail;
    int size;
} List;

static const char *STATUS[] = { "Hoạt động", "Bảo dưỡng", "Ngưng" };
#define NSTATUS 3

/* ---------- Tiếng Việt (UTF-8) ---------- */
/* Cắt chuỗi cho vừa n byte mà không làm vỡ ký tự có dấu */
static void copy_utf8(char *dst, const char *src, int n) {
    int len = (int)strlen(src);
    if (len > n - 1) {
        len = n - 1;
        while (len > 0 && ((unsigned char)src[len] & 0xC0) == 0x80) len--;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

/* In chuỗi vào cột rộng width ký tự (không tính theo byte) */
static void cell(const char *s, int width) {
    int n = 0;
    while (*s && n < width) {
        putchar(*s++);
        while (((unsigned char)*s & 0xC0) == 0x80) putchar(*s++);
        n++;
    }
    while (n++ < width) putchar(' ');
    putchar(' ');
}

/* ---------- Nhập liệu ---------- */
static int get_line(char *buf, int n) {
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode, got;
    if (GetConsoleMode(h, &mode)) {          /* gõ trực tiếp trên cửa sổ lệnh */
        wchar_t w[512];
        if (!ReadConsoleW(h, w, 511, &got, NULL) || got == 0) return 0;
        w[got] = L'\0';
        w[wcscspn(w, L"\r\n")] = L'\0';
        char u[1600];
        if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, u, sizeof u, NULL, NULL)) return 0;
        copy_utf8(buf, u, n);
        return 1;
    }
#endif
    char tmp[1024];
    if (!fgets(tmp, sizeof tmp, stdin)) return 0;
    tmp[strcspn(tmp, "\r\n")] = '\0';
    copy_utf8(buf, tmp, n);
    return 1;
}

static void read_line(const char *msg, char *buf, int n) {
    printf("%s", msg);
    fflush(stdout);
    if (!get_line(buf, n)) {                 /* hết dữ liệu vào */
        printf("\nKết thúc nhập liệu.\n");
        exit(0);
    }
}

/* Chuoi bat buoc: khong rong, khong chua ky tu '|' */
static void read_text(const char *msg, char *buf, int n) {
    for (;;) {
        read_line(msg, buf, n);
        if (buf[0] && !strchr(buf, '|')) return;
        printf("  Không được để trống hoặc chứa ký tự '|'.\n");
    }
}

static int read_int(const char *msg, int min, int max) {
    char s[32], *end;
    for (;;) {
        read_line(msg, s, sizeof s);
        long v = strtol(s, &end, 10);
        if (end != s && *end == '\0' && v >= min && v <= max) return (int)v;
        printf("  Vui lòng nhập số nguyên từ %d đến %d.\n", min, max);
    }
}

static double read_positive(const char *msg, double max) {
    char s[32], *end;
    for (;;) {
        read_line(msg, s, sizeof s);
        double v = strtod(s, &end);
        if (end != s && *end == '\0' && v > 0 && v <= max) return v;
        printf("  Vui lòng nhập số lớn hơn 0 và không quá %.0f.\n", max);
    }
}

static int same_text(const char *a, const char *b) {   /* khong phan biet hoa thuong */
    while (*a && *b)
        if (tolower((unsigned char)*a++) != tolower((unsigned char)*b++)) return 0;
    return *a == *b;
}

/* ---------- Danh sach lien ket kep ---------- */
static void init_list(List *l) { l->head = l->tail = NULL; l->size = 0; }

static Node *find_by_code(const List *l, const char *code) {
    for (Node *p = l->head; p; p = p->next)
        if (same_text(p->data.code, code)) return p;
    return NULL;
}

static Node *find_by_plate(const List *l, const char *plate) {
    for (Node *p = l->head; p; p = p->next)
        if (same_text(p->data.plate, plate)) return p;
    return NULL;
}

static int is_duplicate(const List *l, const Truck *t) {
    return find_by_code(l, t->code) || find_by_plate(l, t->plate);
}

/* Chen nut moi truoc nut cur; cur == NULL nghia la them vao cuoi */
static int insert_before(List *l, Node *cur, Truck t) {
    if (is_duplicate(l, &t)) return 0;
    Node *p = (Node *)malloc(sizeof(Node));
    if (!p) return 0;
    p->data = t;
    p->next = cur;
    p->prev = cur ? cur->prev : l->tail;
    if (p->prev) p->prev->next = p; else l->head = p;
    if (cur) cur->prev = p; else l->tail = p;
    l->size++;
    return 1;
}

static int add_head(List *l, Truck t) { return insert_before(l, l->head, t); }
static int add_tail(List *l, Truck t) { return insert_before(l, NULL, t); }

static int insert_at(List *l, int pos, Truck t) {      /* pos tinh tu 1 */
    Node *cur = l->head;
    for (int i = 1; i < pos && cur; i++) cur = cur->next;
    return insert_before(l, cur, t);
}

static void delete_node(List *l, Node *p) {
    if (p->prev) p->prev->next = p->next; else l->head = p->next;
    if (p->next) p->next->prev = p->prev; else l->tail = p->prev;
    free(p);
    l->size--;
}

static void sort_by_load(List *l, int ascending) {     /* doi du lieu giua cac nut */
    if (l->size < 2) return;
    for (Node *i = l->head; i->next; i = i->next)
        for (Node *j = i->next; j; j = j->next)
            if (ascending ? i->data.load > j->data.load : i->data.load < j->data.load) {
                Truck tmp = i->data; i->data = j->data; j->data = tmp;
            }
}

static void free_list(List *l) {
    while (l->head) delete_node(l, l->head);
}

/* ---------- Hien thi ---------- */
static void print_line(void) {
    for (int i = 0; i < 106; i++) putchar('-');
    putchar('\n');
}
static void print_header(void) {
    static const char *h[] = { "STT", "Mã xe", "Biển số", "Hãng", "Dòng xe", "Năm",
                               "Tấn", "Màu", "Giá(tr)", "Chủ xe", "Trạng thái" };
    static const int w[] = { 3, 6, 11, 9, 9, 4, 5, 6, 7, 18, 10 };
    print_line();
    for (int i = 0; i < 11; i++) cell(h[i], w[i]);
    putchar('\n');
    print_line();
}
static void print_row(int i, const Truck *t) {
    printf("%-3d ", i);
    cell(t->code, 6);  cell(t->plate, 11);
    cell(t->brand, 9); cell(t->model, 9);
    printf("%-4d %-5.1f ", t->year, t->load);
    cell(t->color, 6);
    printf("%-7.0f ", t->value);
    cell(t->owner, 18); cell(t->status, 10);
    putchar('\n');
}
static void print_detail(const Truck *t) {
    printf("  Mã xe        : %s\n  Biển số      : %s\n", t->code, t->plate);
    printf("  Hãng / Dòng  : %s / %s\n", t->brand, t->model);
    printf("  Năm sản xuất : %d\n  Tải trọng    : %.2f tấn\n", t->year, t->load);
    printf("  Màu xe       : %s\n  Giá trị      : %.0f triệu đồng\n", t->color, t->value);
    printf("  Chủ xe       : %s\n  Trạng thái   : %s\n", t->owner, t->status);
}
static void print_list(const List *l, int backward) {
    if (!l->head) { printf("Danh sách rỗng.\n"); return; }
    printf("\nDANH SÁCH XE (%s) - Tổng: %d xe\n",
           backward ? "chiều ngược" : "chiều xuôi", l->size);
    print_header();
    int i = backward ? l->size : 1;
    for (Node *p = backward ? l->tail : l->head; p; p = backward ? p->prev : p->next) {
        print_row(i, &p->data);
        i += backward ? -1 : 1;
    }
    print_line();
}
static void search_by_brand(const List *l, const char *brand) {
    int found = 0, i = 1;
    for (Node *p = l->head; p; p = p->next, i++)
        if (same_text(p->data.brand, brand)) {
            if (!found++) print_header();
            print_row(i, &p->data);
        }
    if (!found) printf("Không tìm thấy xe thuộc hãng \"%s\".\n", brand);
    else printf("Tìm thấy %d xe.\n", found);
}

/* ---------- Thong ke ---------- */
static void stats_by_status(const List *l) {
    if (!l->head) { printf("Danh sách rỗng.\n"); return; }
    putchar('\n'); cell("Trạng thái", 14); cell("Số xe", 8); cell("Tổng tải trọng (t)", 18); putchar('\n');
    printf("------------------------------------------\n");
    for (int k = 0; k < NSTATUS; k++) {
        int n = 0; double sum = 0;
        for (Node *p = l->head; p; p = p->next)
            if (same_text(p->data.status, STATUS[k])) { n++; sum += p->data.load; }
        cell(STATUS[k], 14); printf("%-8d %-18.1f\n", n, sum);
    }
    printf("------------------------------------------\n");
    printf("Tổng số xe: %d\n", l->size);
}
static void stats_by_brand(const List *l) {
    if (!l->head) { printf("Danh sách rỗng.\n"); return; }
    putchar('\n'); cell("Hãng xe", 20); cell("Số xe", 8); cell("Tổng tải trọng (t)", 18); putchar('\n');
    printf("------------------------------------------------\n");
    for (Node *p = l->head; p; p = p->next) {
        Node *q = l->head;
        while (q != p && !same_text(q->data.brand, p->data.brand)) q = q->next;
        if (q != p) continue;               /* hang nay da thong ke */
        int n = 0; double sum = 0;
        for (q = p; q; q = q->next)
            if (same_text(q->data.brand, p->data.brand)) { n++; sum += q->data.load; }
        cell(p->data.brand, 20); printf("%-8d %-18.1f\n", n, sum);
    }
}

/* ---------- Tep ---------- */
static int save_file(const List *l, const char *fn) {
    FILE *f = fopen(fn, "w");
    if (!f) return 0;
    for (Node *p = l->head; p; p = p->next) {
        const Truck *t = &p->data;
        fprintf(f, "%s|%s|%s|%s|%d|%.2f|%s|%.0f|%s|%s\n", t->code, t->plate, t->brand,
                t->model, t->year, t->load, t->color, t->value, t->owner, t->status);
    }
    return fclose(f) == 0;
}
static int load_file(List *l, const char *fn) {
    FILE *f = fopen(fn, "r");
    if (!f) return 0;
    char line[512];
    int n = 0;
    while (fgets(line, sizeof line, f)) {
        Truck t;
        if (sscanf(line, "%11[^|]|%15[^|]|%47[^|]|%47[^|]|%d|%f|%31[^|]|%lf|%79[^|]|%31[^\r\n]",
                   t.code, t.plate, t.brand, t.model, &t.year, &t.load,
                   t.color, &t.value, t.owner, t.status) == 10) {
            /* tệp cũ lưu trạng thái không dấu */
            static const char *old[] = { "Hoat dong", "Bao duong", "Ngung" };
            for (int k = 0; k < NSTATUS; k++)
                if (same_text(t.status, old[k])) strcpy(t.status, STATUS[k]);
            n += add_tail(l, t);
        }
    }
    fclose(f);
    return n;
}

/* ---------- Giao dien ---------- */
static void input_info(Truck *t) {          /* cac truong duoc phep cap nhat */
    read_text("  Hãng xe            : ", t->brand, sizeof t->brand);
    read_text("  Dòng xe            : ", t->model, sizeof t->model);
    t->year = read_int("  Năm sản xuất       : ", 1980, 2026);
    t->load = (float)read_positive("  Tải trọng (tấn)    : ", 100);
    read_text("  Màu xe             : ", t->color, sizeof t->color);
    t->value = read_positive("  Giá trị (triệu)    : ", 100000);
    read_text("  Chủ xe             : ", t->owner, sizeof t->owner);
    int k = read_int("  Trạng thái (1-Hoạt động, 2-Bảo dưỡng, 3-Ngưng): ", 1, NSTATUS);
    strcpy(t->status, STATUS[k - 1]);
}

static void add_truck(List *l, int choice) {
    Truck t;
    printf("Nhập thông tin xe:\n");
    read_text("  Mã xe              : ", t.code, sizeof t.code);
    if (find_by_code(l, t.code)) { printf("Mã xe đã tồn tại!\n"); return; }
    read_text("  Biển số            : ", t.plate, sizeof t.plate);
    if (find_by_plate(l, t.plate)) { printf("Biển số đã tồn tại!\n"); return; }
    input_info(&t);
    int ok;
    if (choice == 1) ok = add_head(l, t);
    else if (choice == 2) ok = add_tail(l, t);
    else ok = insert_at(l, read_int("  Vị trí chèn        : ", 1, l->size + 1), t);
    printf(ok ? "Thêm xe thành công.\n" : "Không đủ bộ nhớ!\n");
}

/* Tìm xe theo mã xe hoặc biển số */
static Node *ask_truck(const List *l) {
    char key[48];
    read_text("Nhập mã xe hoặc biển số: ", key, sizeof key);
    Node *p = find_by_code(l, key);
    if (!p) p = find_by_plate(l, key);
    if (!p) printf("Không tìm thấy xe \"%s\".\n", key);
    return p;
}

static void menu(void) {
    printf("\n========== QUẢN LÝ DỮ LIỆU Ô TÔ TẢI ==========\n");
    printf(" 1. Thêm xe vào đầu danh sách\n");
    printf(" 2. Thêm xe vào cuối danh sách\n");
    printf(" 3. Chèn xe vào vị trí bất kỳ\n");
    printf(" 4. Xóa xe theo biển số\n");
    printf(" 5. Tìm xe theo mã xe hoặc biển số\n");
    printf(" 6. Tìm xe theo hãng\n");
    printf(" 7. Cập nhật thông tin xe\n");
    printf(" 8. Hiển thị danh sách (xuôi)\n");
    printf(" 9. Hiển thị danh sách (ngược)\n");
    printf("10. Sắp xếp theo tải trọng\n");
    printf("11. Thống kê theo trạng thái\n");
    printf("12. Thống kê theo hãng xe\n");
    printf("13. Lưu danh sách ra tệp\n");
    printf(" 0. Thoát\n");
    printf("==============================================\n");
}

int main(void) {
    List l;
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    init_list(&l);
    int n = load_file(&l, FILE_NAME);
    if (n) printf("Đã đọc %d xe từ tệp %s.\n", n, FILE_NAME);
    int ch, changed = 0;
    do {
        menu();
        ch = read_int("Chọn chức năng: ", 0, 13);
        char key[48];
        Node *p;
        switch (ch) {
        case 1: case 2: case 3: {
            int old = l.size;
            add_truck(&l, ch);
            if (l.size != old) changed = 1;
            break;
        }
        case 4:
            read_text("Nhập biển số cần xóa: ", key, sizeof key);
            p = find_by_plate(&l, key);
            if (!p) { printf("Không tìm thấy xe %s.\n", key); break; }
            print_detail(&p->data);
            read_line("Xác nhận xóa (c/k): ", key, sizeof key);
            if (same_text(key, "c")) { delete_node(&l, p); changed = 1; printf("Đã xóa xe.\n"); }
            else printf("Đã hủy thao tác xóa.\n");
            break;
        case 5:
            p = ask_truck(&l);
            if (p) print_detail(&p->data);
            break;
        case 6:
            read_text("Nhập hãng xe cần tìm: ", key, sizeof key);
            search_by_brand(&l, key);
            break;
        case 7:
            p = ask_truck(&l);
            if (!p) break;
            print_detail(&p->data);
            printf("Nhập thông tin mới (giữ nguyên mã xe và biển số):\n");
            input_info(&p->data);
            changed = 1;
            printf("Cập nhật thành công.\n");
            break;
        case 8: print_list(&l, 0); break;
        case 9: print_list(&l, 1); break;
        case 10:
            n = read_int("Sắp xếp (1: tăng dần, 2: giảm dần): ", 1, 2);
            sort_by_load(&l, n == 1);
            if (l.size > 1) changed = 1;
            print_list(&l, 0);
            break;
        case 11: stats_by_status(&l); break;
        case 12: stats_by_brand(&l); break;
        case 13:
            if (save_file(&l, FILE_NAME)) { changed = 0; printf("Đã lưu %d xe vào tệp %s.\n", l.size, FILE_NAME); }
            else printf("Lỗi ghi tệp!\n");
            break;
        case 0:
            if (changed) {
                read_line("Dữ liệu chưa lưu. Lưu trước khi thoát? (c/k): ", key, sizeof key);
                if (same_text(key, "c"))
                    printf(save_file(&l, FILE_NAME) ? "Đã lưu dữ liệu.\n" : "Lỗi ghi tệp!\n");
            }
            printf("Kết thúc chương trình.\n");
            break;
        }
    } while (ch != 0);
    free_list(&l);
    return 0;
}
