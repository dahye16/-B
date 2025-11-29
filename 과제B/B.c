#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ===== 기본 설정 ===== */

#define NAME_LEN 50
#define DATA_FILE "dataset_id_ascending.csv"
#define REPEAT_COUNT 1000   // 과제 조건: 1000회 반복

typedef struct {
    int id;
    char name[NAME_LEN];
    char gender;   // 'M', 'F' 등
    int kor;
    int eng;
    int math;
    int sum;       // kor+eng+math
} Student;

typedef enum {
    KEY_ID,
    KEY_NAME,
    KEY_GENDER,
    KEY_SUM
} SortKey;

typedef enum {
    ORDER_ASC,
    ORDER_DESC
} SortOrder;

/* ===== 전역 상태 (비교/메모리/정렬 기준) ===== */

long long g_compare_count = 0;
long long g_mem_current = 0;
long long g_mem_peak = 0;

SortKey g_sort_key = KEY_ID;
SortOrder g_sort_order = ORDER_ASC;

/* ===== 메모리 카운팅용 래퍼 ===== */

void* my_malloc(size_t size) {
    void* p = malloc(size);
    if (p != NULL) {
        g_mem_current += (long long)size;
        if (g_mem_current > g_mem_peak) g_mem_peak = g_mem_current;
    }
    return p;
}

void my_free(void* p, size_t size) {
    if (p != NULL) {
        free(p);
        g_mem_current -= (long long)size;
        if (g_mem_current < 0) g_mem_current = 0;
    }
}

/* ===== 학생 비교 함수 ===== */

int student_compare(const Student* a, const Student* b) {
    g_compare_count++;

    int cmp = 0;
    switch (g_sort_key) {
    case KEY_ID:
        if (a->id < b->id) cmp = -1;
        else if (a->id > b->id) cmp = 1;
        else cmp = 0;
        break;

    case KEY_NAME:
        cmp = strcmp(a->name, b->name);
        break;

    case KEY_GENDER:
        if (a->gender < b->gender) cmp = -1;
        else if (a->gender > b->gender) cmp = 1;
        else cmp = 0;
        break;

    case KEY_SUM: {
        int sumA = a->sum;
        int sumB = b->sum;
        if (sumA < sumB) cmp = -1;
        else if (sumA > sumB) cmp = 1;
        else {
            // 합이 같으면 국어, 영어, 수학 순으로 더 큰 사람 우선
            if (a->kor != b->kor)
                cmp = (a->kor < b->kor) ? -1 : 1;
            else if (a->eng != b->eng)
                cmp = (a->eng < b->eng) ? -1 : 1;
            else if (a->math != b->math)
                cmp = (a->math < b->math) ? -1 : 1;
            else
                cmp = 0;
        }
        break;
    }
    }

    if (g_sort_order == ORDER_DESC) cmp = -cmp;
    return cmp;
}

/* ===== CSV 로딩 ===== */
/* CSV 예: 1001,Kim,M,90,80,70 */

int load_students(const char* filename, Student** out_arr) {
    FILE* fp = fopen(filename, "r");
    if (!fp) {
        perror("fopen");
        return 0;
    }

    int capacity = 100;
    int count = 0;
    Student* arr = (Student*)malloc(sizeof(Student) * capacity);
    char line[512];

    while (fgets(line, sizeof(line), fp)) {
        if (line[0] == '\n' || line[0] == '\r') continue;

        Student s;
        char gender_str[16];

        int parsed = sscanf(line, "%d,%49[^,],%15[^,],%d,%d,%d",
            &s.id, s.name, gender_str,
            &s.kor, &s.eng, &s.math);
        if (parsed != 6) continue;

        s.gender = gender_str[0];
        s.sum = s.kor + s.eng + s.math;

        if (count >= capacity) {
            capacity *= 2;
            arr = (Student*)realloc(arr, sizeof(Student) * capacity);
        }
        arr[count++] = s;
    }

    fclose(fp);
    *out_arr = arr;
    return count;
}

/* ===== 중복 체크 (Tree/AVL 스킵용) ===== */

int has_duplicate(const Student* arr, int n, SortKey key) {
    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            int dup = 0;
            switch (key) {
            case KEY_ID:
                dup = (arr[i].id == arr[j].id);
                break;
            case KEY_NAME:
                dup = (strcmp(arr[i].name, arr[j].name) == 0);
                break;
            case KEY_GENDER:
                dup = (arr[i].gender == arr[j].gender);
                break;
            case KEY_SUM:
                dup = (arr[i].sum == arr[j].sum &&
                    arr[i].kor == arr[j].kor &&
                    arr[i].eng == arr[j].eng &&
                    arr[i].math == arr[j].math);
                break;
            }
            if (dup) return 1;
        }
    }
    return 0;
}

/* ===== 과제 B: 개선 Shell / Quick / Tree 정렬 ===== */

/* ---------- 1. 개선 Shell Sort (Knuth gap sequence) ---------- */

void shell_sort_improved(Student* a, int n) {
    // Knuth sequence: 1, 4, 13, 40, ... (gap < n/3)
    int gap = 1;
    while (gap < n / 3) {
        gap = 3 * gap + 1;
    }

    while (gap >= 1) {
        for (int i = gap; i < n; ++i) {
            Student temp = a[i];
            int j = i;
            while (j >= gap && student_compare(&a[j - gap], &temp) > 0) {
                a[j] = a[j - gap];
                j -= gap;
            }
            a[j] = temp;
        }
        gap = (gap - 1) / 3;
    }
}

/* ---------- 2. 개선 Quick Sort (median-of-three + 작은 구간 삽입정렬) ---------- */

#define QS_INSERTION_THRESHOLD 16

// 작은 구간에 사용할 삽입 정렬
void insertion_sort_range(Student* a, int left, int right) {
    for (int i = left + 1; i <= right; ++i) {
        Student key = a[i];
        int j = i - 1;
        while (j >= left && student_compare(&a[j], &key) > 0) {
            a[j + 1] = a[j];
            j--;
        }
        a[j + 1] = key;
    }
}

// median-of-three 피벗 선택
int median_of_three(Student* a, int left, int right) {
    int mid = (left + right) / 2;

    if (student_compare(&a[mid], &a[left]) < 0) {
        Student tmp = a[left]; a[left] = a[mid]; a[mid] = tmp;
    }
    if (student_compare(&a[right], &a[left]) < 0) {
        Student tmp = a[left]; a[left] = a[right]; a[right] = tmp;
    }
    if (student_compare(&a[right], &a[mid]) < 0) {
        Student tmp = a[mid]; a[mid] = a[right]; a[right] = tmp;
    }

    // 이제 a[mid]가 median, partition 편하게 right-1로 이동
    Student tmp = a[mid];
    a[mid] = a[right - 1];
    a[right - 1] = tmp;

    return right - 1;  // pivot index
}

void quick_sort_improved_rec(Student* a, int left, int right) {
    int len = right - left + 1;
    if (len <= QS_INSERTION_THRESHOLD) {
        insertion_sort_range(a, left, right);
        return;
    }

    int pivot_index = median_of_three(a, left, right);
    Student pivot = a[pivot_index];

    int i = left;
    int j = right - 1; // pivot은 right-1에 있음

    while (1) {
        while (student_compare(&a[++i], &pivot) < 0) {}
        while (student_compare(&a[--j], &pivot) > 0) {}
        if (i < j) {
            Student tmp = a[i]; a[i] = a[j]; a[j] = tmp;
        }
        else {
            break;
        }
    }

    // pivot을 제자리로 이동
    Student tmp = a[i];
    a[i] = a[pivot_index];
    a[pivot_index] = tmp;

    if (left < i - 1)  quick_sort_improved_rec(a, left, i - 1);
    if (i + 1 < right) quick_sort_improved_rec(a, i + 1, right);
}

void quick_sort_improved(Student* a, int n) {
    quick_sort_improved_rec(a, 0, n - 1);
}

/* ---------- 3. 개선 Tree Sort (AVL Tree) ---------- */

typedef struct AVLNode {
    Student data;
    struct AVLNode* left;
    struct AVLNode* right;
    int height;
} AVLNode;

int avl_height(AVLNode* node) {
    if (!node) return 0;
    return node->height;
}

int avl_max(int a, int b) {
    return (a > b) ? a : b;
}

AVLNode* avl_create_node(const Student* s) {
    AVLNode* node = (AVLNode*)my_malloc(sizeof(AVLNode));
    if (!node) return NULL;
    node->data = *s;
    node->left = node->right = NULL;
    node->height = 1;
    return node;
}

AVLNode* avl_rotate_right(AVLNode* y) {
    AVLNode* x = y->left;
    AVLNode* T2 = x->right;

    x->right = y;
    y->left = T2;

    y->height = avl_max(avl_height(y->left), avl_height(y->right)) + 1;
    x->height = avl_max(avl_height(x->left), avl_height(x->right)) + 1;

    return x;
}

AVLNode* avl_rotate_left(AVLNode* x) {
    AVLNode* y = x->right;
    AVLNode* T2 = y->left;

    y->left = x;
    x->right = T2;

    x->height = avl_max(avl_height(x->left), avl_height(x->right)) + 1;
    y->height = avl_max(avl_height(y->left), avl_height(y->right)) + 1;

    return y;
}

int avl_get_balance(AVLNode* node) {
    if (!node) return 0;
    return avl_height(node->left) - avl_height(node->right);
}

// AVL 삽입 (중복 없는 key라고 가정 – 중복 있으면 main에서 아예 Tree를 안 씀)
AVLNode* avl_insert(AVLNode* node, const Student* s) {
    if (!node) {
        return avl_create_node(s);
    }

    int cmp = student_compare(s, &node->data);
    if (cmp < 0) {
        node->left = avl_insert(node->left, s);
    }
    else { // cmp > 0 인 경우만 사용 (중복 없음)
        node->right = avl_insert(node->right, s);
    }

    node->height = 1 + avl_max(avl_height(node->left), avl_height(node->right));

    int balance = avl_get_balance(node);

    // LL
    if (balance > 1 && student_compare(s, &node->left->data) < 0)
        return avl_rotate_right(node);

    // RR
    if (balance < -1 && student_compare(s, &node->right->data) > 0)
        return avl_rotate_left(node);

    // LR
    if (balance > 1 && student_compare(s, &node->left->data) > 0) {
        node->left = avl_rotate_left(node->left);
        return avl_rotate_right(node);
    }

    // RL
    if (balance < -1 && student_compare(s, &node->right->data) < 0) {
        node->right = avl_rotate_right(node->right);
        return avl_rotate_left(node);
    }

    return node;
}

void avl_inorder(AVLNode* root, Student* a, int* idx) {
    if (!root) return;
    avl_inorder(root->left, a, idx);
    a[(*idx)++] = root->data;
    avl_inorder(root->right, a, idx);
}

void avl_free(AVLNode* root) {
    if (!root) return;
    avl_free(root->left);
    avl_free(root->right);
    my_free(root, sizeof(AVLNode));
}

void tree_sort_avl(Student* a, int n) {
    AVLNode* root = NULL;
    for (int i = 0; i < n; ++i) {
        root = avl_insert(root, &a[i]);
    }
    int idx = 0;
    avl_inorder(root, a, &idx);
    avl_free(root);
}

/* ===== 공통: 정렬 성능 측정 함수 ===== */

typedef void (*SortFunc)(Student*, int);

void run_sort_experiment(const char* sort_name,
    SortFunc sort_func,
    Student* src, int n,
    SortKey key, SortOrder order,
    int repeat) {
    Student* work = (Student*)malloc(sizeof(Student) * n);
    if (!work) {
        printf("Memory alloc failed for work array.\n");
        return;
    }

    long long total_comp = 0;
    long long total_mem = 0;

    for (int r = 0; r < repeat; ++r) {
        memcpy(work, src, sizeof(Student) * n);

        g_sort_key = key;
        g_sort_order = order;
        g_compare_count = 0;
        g_mem_current = 0;
        g_mem_peak = 0;

        sort_func(work, n);

        total_comp += g_compare_count;
        total_mem += g_mem_peak;
    }

    free(work);

    double avg_comp = (double)total_comp / repeat;
    double avg_mem = (double)total_mem / repeat;

    const char* key_name;
    switch (key) {
    case KEY_ID:     key_name = "ID"; break;
    case KEY_NAME:   key_name = "NAME"; break;
    case KEY_GENDER: key_name = "GENDER"; break;
    case KEY_SUM:    key_name = "SUM"; break;
    default:         key_name = "?"; break;
    }
    const char* ord_name = (order == ORDER_ASC) ? "ASC" : "DESC";

    printf("%-15s | key=%-6s | %4s | avg_comp=%15.2f | avg_mem=%10.2f bytes\n",
        sort_name, key_name, ord_name, avg_comp, avg_mem);
}

/* ===== 메인 (과제 B) ===== */

int main(void) {
    Student* students = NULL;
    int n = load_students(DATA_FILE, &students);
    if (n <= 0) {
        printf("No data loaded. Check CSV file.\n");
        return 0;
    }

    printf("Loaded %d students from %s\n\n", n, DATA_FILE);

    int dup_id = has_duplicate(students, n, KEY_ID);
    int dup_name = has_duplicate(students, n, KEY_NAME);
    int dup_gender = has_duplicate(students, n, KEY_GENDER);
    int dup_sum = has_duplicate(students, n, KEY_SUM);

    printf("Duplicate check:\n");
    printf("  ID     : %s\n", dup_id ? "YES" : "NO");
    printf("  NAME   : %s\n", dup_name ? "YES" : "NO");
    printf("  GENDER : %s\n", dup_gender ? "YES" : "NO");
    printf("  SUM    : %s\n\n", dup_sum ? "YES" : "NO");

    SortKey keys[] = { KEY_ID, KEY_NAME, KEY_GENDER, KEY_SUM };
    SortOrder orders[] = { ORDER_ASC, ORDER_DESC };

    for (int k = 0; k < 4; ++k) {
        SortKey key = keys[k];

        int dup = 0;
        if (key == KEY_ID) dup = dup_id;
        else if (key == KEY_NAME) dup = dup_name;
        else if (key == KEY_GENDER) dup = dup_gender;
        else if (key == KEY_SUM) dup = dup_sum;

        const char* key_label =
            (key == KEY_ID) ? "ID" :
            (key == KEY_NAME) ? "NAME" :
            (key == KEY_GENDER) ? "GENDER" : "SUM";

        printf("============================================================\n");
        printf("[Improved] Sorting key=%d (%s)\n", key, key_label);
        printf("============================================================\n");

        for (int o = 0; o < 2; ++o) {
            SortOrder order = orders[o];
            const char* ord_label = (order == ORDER_ASC) ? "ASC" : "DESC";

            printf("---- Order: %s ----\n", ord_label);

            // GENDER 기준은 과제 A 조건상 Stable만 허용 → 개선 Shell/Quick/Tree는 스킵
            if (key == KEY_GENDER) {
                printf("Shell_improved | GENDER: skipped (must be stable sort only)\n");
                printf("Quick_improved | GENDER: skipped (must be stable sort only)\n");
                printf("Tree_AVL      | GENDER: skipped (must be stable sort only)\n\n");
                continue;
            }

            // 개선 Shell
            run_sort_experiment("Shell_improved",
                shell_sort_improved,
                students, n, key, order, REPEAT_COUNT);

            // 개선 Quick
            run_sort_experiment("Quick_improved",
                quick_sort_improved,
                students, n, key, order, REPEAT_COUNT);

            // 개선 Tree (AVL) – 중복 있으면 사용하지 않음
            if (!dup) {
                run_sort_experiment("Tree_AVL",
                    tree_sort_avl,
                    students, n, key, order, REPEAT_COUNT);
            }
            else {
                printf("Tree_AVL      | key has duplicates -> skipped (as required)\n");
            }

            printf("\n");
        }
    }

    free(students);
    return 0;
}
