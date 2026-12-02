
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

/*
========================================================
 SMART DIGITAL LIBRARY RECORD VALIDATOR
 TIME AND SPACE COMPLEXITY ANALYSIS
========================================================

Time Complexity:
O(n^2 * W^2 * L)

Space Complexity:
O(n * L + W * L)

Where:
n = Number of book records
L = Maximum length of a text field
W = Maximum number of words in a title

The program compares book records pairwise to identify
exact duplicates, near duplicates and ISBN conflicts.

========================================================
*/

#define MAX_BOOKS 500
#define MAX_FIELD 256
#define MAX_WORDS 100
#define CURRENT_YEAR 2026
#define THRESHOLD 0.70

typedef struct {
    char fields[8][MAX_FIELD];
} Book;

typedef struct {
    char issues[12][MAX_FIELD];
    int count;
} IssueList;

Book books[MAX_BOOKS];
IssueList issues[MAX_BOOKS];
int scores[MAX_BOOKS];
int bookCount = 0;


/* Time Complexity: O(L)
   Space Complexity: O(1) */

void trim(char text[]) {
    int start = 0;
    int end = (int)strlen(text) - 1;

    while (isspace((unsigned char)text[start])) {
        start++;
    }

    while (end >= start && isspace((unsigned char)text[end])) {
        text[end] = '\0';
        end--;
    }

    if (start > 0) {
        memmove(text, text + start, strlen(text + start) + 1);
    }
}


/* Time Complexity: O(L)
   Space Complexity: O(L) */

void normalize(char text[]) {
    int i;
    int j = 0;
    int space = 0;
    char temp[MAX_FIELD];

    for (i = 0; text[i] != '\0'; i++) {
        unsigned char ch = (unsigned char)text[i];

        if (isspace(ch)) {
            if (j > 0) {
                space = 1;
            }
        } else {
            if (space) {
                temp[j++] = ' ';
                space = 0;
            }
            temp[j++] = (char)tolower(ch);
        }
    }

    temp[j] = '\0';
    strcpy(text, temp);
}


/* Time Complexity: O(L)
   Space Complexity: O(L) */

void cleanISBN(char isbn[]) {
    char temp[MAX_FIELD];
    int i, j = 0;

    for (i = 0; isbn[i] != '\0'; i++) {
        if (isbn[i] != '-' && !isspace((unsigned char)isbn[i])) {
            temp[j++] = (char)toupper((unsigned char)isbn[i]);
        }
    }

    temp[j] = '\0';
    strcpy(isbn, temp);
}


/* Time Complexity: O(L)
   Space Complexity: O(L) */

int validISBN(char value[]) {
    char isbn[MAX_FIELD];
    int i, total = 0;

    strcpy(isbn, value);
    cleanISBN(isbn);

    if (strlen(isbn) == 13) {
        for (i = 0; i < 12; i++) {
            if (!isdigit((unsigned char)isbn[i])) {
                return 0;
            }

            total += (isbn[i] - '0') * (i % 2 == 0 ? 1 : 3);
        }

        if (!isdigit((unsigned char)isbn[12])) {
            return 0;
        }

        return ((10 - total % 10) % 10) == isbn[12] - '0';
    }

    if (strlen(isbn) == 10) {
        for (i = 0; i < 10; i++) {
            int digit;

            if (isbn[i] == 'X' && i == 9) {
                digit = 10;
            } else if (isdigit((unsigned char)isbn[i])) {
                digit = isbn[i] - '0';
            } else {
                return 0;
            }

            total += digit * (10 - i);
        }

        return total % 11 == 0;
    }

    return 0;
}


/* Time Complexity: O(n * L)
   Space Complexity: O(n * L) */

int loadRecords(char path[]) {
    FILE *file = fopen(path, "r");
    char line[2048];
    int i;

    if (file == NULL) {
        printf("Cannot open dataset: %s\n", path);
        return 0;
    }

    bookCount = 0;

    /* Skip CSV header */
    if (fgets(line, sizeof(line), file) == NULL) {
        fclose(file);
        return 1;
    }

    while (fgets(line, sizeof(line), file) != NULL
           && bookCount < MAX_BOOKS) {

        char *token;

        line[strcspn(line, "\r\n")] = '\0';

        token = strtok(line, ",");

        for (i = 0; i < 8; i++) {
            if (token != NULL) {
                strncpy(
                    books[bookCount].fields[i],
                    token,
                    MAX_FIELD - 1
                );

                books[bookCount].fields[i][MAX_FIELD - 1] = '\0';
                trim(books[bookCount].fields[i]);

                token = strtok(NULL, ",");
            } else {
                books[bookCount].fields[i][0] = '\0';
            }
        }

        bookCount++;
    }

    fclose(file);
    return 1;
}


/* Time Complexity: O(L)
   Space Complexity: O(L) */

void addIssue(int index, char message[]) {
    if (issues[index].count < 12) {
        strcpy(
            issues[index].issues[issues[index].count],
            message
        );

        issues[index].count++;
    }
}


/* Time Complexity: O(L)
   Space Complexity: O(L) */

void validateRecord(int index) {
    int i;
    char *names[] = {
        "Book ID", "Title", "Author", "ISBN",
        "Publisher", "Year", "Category", "Edition"
    };

    issues[index].count = 0;

    for (i = 0; i < 8; i++) {
        if (books[index].fields[i][0] == '\0') {
            char message[MAX_FIELD];

            snprintf(message, sizeof(message),
                     "Missing %s", names[i]);

            addIssue(index, message);
        }
    }

    if (books[index].fields[3][0] != '\0'
        && !validISBN(books[index].fields[3])) {
        addIssue(index, "Invalid ISBN checksum or format");
    }

    if (books[index].fields[5][0] != '\0') {
        char *end;
        long year = strtol(books[index].fields[5], &end, 10);

        if (*end != '\0') {
            addIssue(index, "Publication year is not numeric");
        } else if (year < 1450 || year > CURRENT_YEAR) {
            addIssue(index, "Publication year outside allowed range");
        }
    }

    if (books[index].fields[7][0] != '\0') {
        char *end;
        long edition = strtol(books[index].fields[7], &end, 10);

        if (*end != '\0') {
            addIssue(index, "Edition must be numeric");
        } else if (edition < 1) {
            addIssue(index, "Edition must be positive");
        }
    }
}


/* Time Complexity: O(L)
   Space Complexity: O(L) */

int exactDuplicate(int a, int b) {
    char title1[MAX_FIELD], title2[MAX_FIELD];
    char author1[MAX_FIELD], author2[MAX_FIELD];
    char isbn1[MAX_FIELD], isbn2[MAX_FIELD];

    strcpy(title1, books[a].fields[1]);
    strcpy(title2, books[b].fields[1]);
    strcpy(author1, books[a].fields[2]);
    strcpy(author2, books[b].fields[2]);
    strcpy(isbn1, books[a].fields[3]);
    strcpy(isbn2, books[b].fields[3]);

    normalize(title1);
    normalize(title2);
    normalize(author1);
    normalize(author2);
    cleanISBN(isbn1);
    cleanISBN(isbn2);

    return strcmp(title1, title2) == 0
        && strcmp(author1, author2) == 0
        && strcmp(isbn1, isbn2) == 0;
}


/* Time Complexity: O(W^2 * L)
   Space Complexity: O(W * L) */

int tokenize(char text[], char words[MAX_WORDS][MAX_FIELD]) {
    char copy[MAX_FIELD];
    char *token;
    int count = 0;
    int i;

    strcpy(copy, text);
    normalize(copy);

    for (i = 0; copy[i] != '\0'; i++) {
        if (!isalnum((unsigned char)copy[i])) {
            copy[i] = ' ';
        }
    }

    token = strtok(copy, " ");

    while (token != NULL && count < MAX_WORDS) {
        int found = 0;
        int j;

        for (j = 0; j < count; j++) {
            if (strcmp(words[j], token) == 0) {
                found = 1;
                break;
            }
        }

        if (!found) {
            strcpy(words[count], token);
            count++;
        }

        token = strtok(NULL, " ");
    }

    return count;
}


/* Time Complexity: O(W^2 * L)
   Space Complexity: O(W * L) */

double jaccard(char first[], char second[]) {
    char a[MAX_WORDS][MAX_FIELD];
    char b[MAX_WORDS][MAX_FIELD];

    int countA = tokenize(first, a);
    int countB = tokenize(second, b);

    int intersection = 0;
    int unionCount;
    int i, j;

    for (i = 0; i < countA; i++) {
        for (j = 0; j < countB; j++) {
            if (strcmp(a[i], b[j]) == 0) {
                intersection++;
                break;
            }
        }
    }

    unionCount = countA + countB - intersection;

    if (unionCount == 0) {
        return 1.0;
    }

    return (double)intersection / unionCount;
}


/* Time Complexity: O(L)
   Space Complexity: O(L) */

int sameAuthor(int a, int b) {
    char first[MAX_FIELD];
    char second[MAX_FIELD];

    strcpy(first, books[a].fields[2]);
    strcpy(second, books[b].fields[2]);

    normalize(first);
    normalize(second);

    return first[0] != '\0' && strcmp(first, second) == 0;
}


/* Time Complexity: O(L)
   Space Complexity: O(L) */

int hasConflict(int a, int b) {
    char isbn1[MAX_FIELD], isbn2[MAX_FIELD];
    char title1[MAX_FIELD], title2[MAX_FIELD];
    char author1[MAX_FIELD], author2[MAX_FIELD];

    strcpy(isbn1, books[a].fields[3]);
    strcpy(isbn2, books[b].fields[3]);

    cleanISBN(isbn1);
    cleanISBN(isbn2);

    if (isbn1[0] == '\0' || strcmp(isbn1, isbn2) != 0
        || !validISBN(isbn1)) {
        return 0;
    }

    strcpy(title1, books[a].fields[1]);
    strcpy(title2, books[b].fields[1]);
    strcpy(author1, books[a].fields[2]);
    strcpy(author2, books[b].fields[2]);

    normalize(title1);
    normalize(title2);
    normalize(author1);
    normalize(author2);

    return strcmp(title1, title2) != 0
        || strcmp(author1, author2) != 0;
}


/* Time Complexity: O(n^2 * W^2 * L)
   Space Complexity: O(W * L) Auxiliary Space */

void calculateScores() {
    int i, j;

    for (i = 0; i < bookCount; i++) {
        int penalty = 0;

        for (j = 0; j < issues[i].count; j++) {
            char *issue = issues[i].issues[j];

            if (strncmp(issue, "Missing", 7) == 0) {
                penalty += 20;
            } else if (strncmp(issue, "Invalid ISBN", 12) == 0) {
                penalty += 20;
            } else if (strncmp(issue, "Publication year", 16) == 0) {
                penalty += 15;
            } else if (strncmp(issue, "Edition", 7) == 0) {
                penalty += 10;
            }
        }

        scores[i] = 100 - penalty;
        if (scores[i] < 0) {
            scores[i] = 0;
        }
    }

    for (i = 0; i < bookCount; i++) {
        for (j = i + 1; j < bookCount; j++) {
            if (exactDuplicate(i, j)) {
                scores[i] -= 15;
                scores[j] -= 15;
            }

            if (books[i].fields[1][0] != '\0'
                && books[j].fields[1][0] != '\0'
                && sameAuthor(i, j)
                && jaccard(
                    books[i].fields[1],
                    books[j].fields[1]
                ) >= THRESHOLD) {

                scores[i] -= 10;
                scores[j] -= 10;
            }

            if (hasConflict(i, j)) {
                scores[i] -= 20;
                scores[j] -= 20;
            }
        }
    }

    for (i = 0; i < bookCount; i++) {
        if (scores[i] < 0) {
            scores[i] = 0;
        }
    }
}


/* Time Complexity: O(L)
   Space Complexity: O(L) */

void printSuggestions(FILE *out, int index) {
    int j;

    for (j = 0; j < issues[index].count; j++) {
        char *issue = issues[index].issues[j];

        if (strcmp(issue, "Missing Author") == 0) {
            fprintf(out, "  [SUGGESTION] Enter author information\n");
        } else if (strcmp(issue, "Missing Title") == 0) {
            fprintf(out, "  [SUGGESTION] Enter book title\n");
        } else if (strcmp(issue, "Missing Publisher") == 0) {
            fprintf(out, "  [SUGGESTION] Enter publisher information\n");
        } else if (strcmp(issue, "Missing Year") == 0) {
            fprintf(out, "  [SUGGESTION] Verify publication year\n");
        } else if (strcmp(issue, "Invalid ISBN checksum or format") == 0) {
            fprintf(out, "  [SUGGESTION] Verify ISBN using original book\n");
        }
    }

    if (books[index].fields[1][0] != '\0') {
        char title[MAX_FIELD];

        strcpy(title, books[index].fields[1]);

        if (strcmp(title, books[index].fields[1]) == 0) {
            int i;
            int extra = 0;

            for (i = 0; title[i] != '\0'; i++) {
                if (isspace((unsigned char)title[i])
                    && i > 0 && isspace((unsigned char)title[i - 1])) {
                    extra = 1;
                }
            }

            if (extra) {
                fprintf(out, "  [SUGGESTION] Remove repeated spaces from title\n");
            }
        }
    }
}


/* Time Complexity: O(n^2 * W^2 * L)
   Space Complexity: O(W * L) Auxiliary Space */

void printReport(FILE *out) {
    int i, j;
    int exactCount = 0;
    int nearCount = 0;
    int conflictCount = 0;
    double totalScore = 0;
    time_t now = time(NULL);

    fprintf(out, "=======================================================\n");
    fprintf(out, "SMART DIGITAL LIBRARY RECORD VALIDATION REPORT\n");
    fprintf(out, "=======================================================\n");

    fprintf(out, "Generated: %s", ctime(&now));
    fprintf(out, "Total records: %d\n", bookCount);

    fprintf(out, "\n1. RECORD VALIDATION\n");

    for (i = 0; i < bookCount; i++) {
        fprintf(out, "\nBook ID: %s\n", books[i].fields[0]);
        fprintf(out, "Title: %s\n", books[i].fields[1]);
        fprintf(out, "Quality score: %d/100\n", scores[i]);

        totalScore += scores[i];

        if (issues[i].count == 0) {
            fprintf(out, "No basic validation errors\n");
        }

        for (j = 0; j < issues[i].count; j++) {
            fprintf(out, "  [ERROR] %s\n", issues[i].issues[j]);
        }

        printSuggestions(out, i);
    }

    fprintf(out, "\n2. EXACT DUPLICATES\n");

    for (i = 0; i < bookCount; i++) {
        int first = 1;

        for (j = i + 1; j < bookCount; j++) {
            if (exactDuplicate(i, j)) {
                if (first) {
                    fprintf(out, "Duplicate candidates: %s ", books[i].fields[0]);
                    first = 0;
                }

                fprintf(out, "%s ", books[j].fields[0]);
            }
        }

        if (!first) {
            fprintf(out, "\n");
            exactCount++;
        }
    }

    if (exactCount == 0) {
        fprintf(out, "No exact duplicate groups found.\n");
    }

    fprintf(out, "\n3. NEAR DUPLICATES\n");

    for (i = 0; i < bookCount; i++) {
        for (j = i + 1; j < bookCount; j++) {
            double score;

            if (books[i].fields[1][0] == '\0'
                || books[j].fields[1][0] == '\0'
                || !sameAuthor(i, j)) {
                continue;
            }

            score = jaccard(
                books[i].fields[1],
                books[j].fields[1]
            );

            if (score >= THRESHOLD) {
                fprintf(out, "%s <-> %s | Similarity: %.2f%%\n",
                    books[i].fields[0],
                    books[j].fields[0],
                    score * 100
                );

                nearCount++;
            }
        }
    }

    if (nearCount == 0) {
        fprintf(out, "No near-duplicate pairs found.\n");
    }

    fprintf(out, "\n4. ISBN CONFLICTS\n");

    for (i = 0; i < bookCount; i++) {
        for (j = i + 1; j < bookCount; j++) {
            if (hasConflict(i, j)) {
                fprintf(out, "Conflict: %s and %s | ISBN: %s\n",
                    books[i].fields[0],
                    books[j].fields[0],
                    books[i].fields[3]
                );

                conflictCount++;
            }
        }
    }

    if (conflictCount == 0) {
        fprintf(out, "No ISBN conflicts found.\n");
    }

    fprintf(out, "\n5. COLLECTION SUMMARY\n");
    fprintf(out, "Exact duplicate pairs/groups found: %d\n", exactCount);
    fprintf(out, "Near-duplicate pairs: %d\n", nearCount);
    fprintf(out, "ISBN conflict pairs: %d\n", conflictCount);

    if (bookCount > 0) {
        double overall = totalScore / bookCount;

        fprintf(out, "Overall quality score: %.2f/100\n", overall);

        if (overall >= 85) {
            fprintf(out, "Collection status: Good\n");
        } else if (overall >= 60) {
            fprintf(out, "Collection status: Needs improvement\n");
        } else {
            fprintf(out, "Collection status: Poor\n");
        }
    } else {
        fprintf(out, "Overall quality score: 100.00/100\n");
        fprintf(out, "Collection status: Empty collection\n");
    }

    fprintf(out, "=======================================================\n");
}


/* Time Complexity: O(n^2 * W^2 * L)
   Space Complexity: O(1) Auxiliary Space */

void saveReport() {
    char reportPath[512];
    char historyPath[512];
    FILE *report;
    FILE *history;
    time_t now = time(NULL);

    strftime(
        reportPath,
        sizeof(reportPath),
        "Reports/report_%Y%m%d_%H%M%S.txt",
        localtime(&now)
    );

    strcpy(historyPath, "History/validation_history.txt");

    report = fopen(reportPath, "w");

    if (report == NULL) {
        printf("Could not save report. Check Reports folder.\n");
        return;
    }

    printReport(report);
    fclose(report);

    history = fopen(historyPath, "a");

    if (history == NULL) {
        printf("Could not save history. Check History folder.\n");
        return;
    }

    fprintf(history, "\n\n");
    printReport(history);
    fclose(history);

    printf("Report saved: %s\n", reportPath);
}


/* Time Complexity: O(H)
   Space Complexity: O(1)

   H = Size of history file */

void viewHistory() {
    FILE *file = fopen("History/validation_history.txt", "r");
    char line[1024];

    if (file == NULL) {
        printf("No validation history available.\n");
        return;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        printf("%s", line);
    }

    fclose(file);
}


/* Time Complexity: O(n^2 * W^2 * L) per validation
   Space Complexity: O(1) Auxiliary Space

   Note: The stored records require O(n * L) space.
*/

int main() {
    int choice;
    int i;

    while (1) {
        printf("\n========================================\n");
        printf("DIGITAL LIBRARY RECORD VALIDATOR\n");
        printf("========================================\n");
        printf("1. Validate library records\n");
        printf("2. View validation history\n");
        printf("0. Exit\n");
        printf("Enter choice: ");

        if (scanf("%d", &choice) != 1) {
            printf("Invalid input.\n");
            return 1;
        }

        if (choice == 1) {
            if (!loadRecords("Dataset/library_records.csv")) {
                continue;
            }

            for (i = 0; i < bookCount; i++) {
                validateRecord(i);
            }

            calculateScores();
            printReport(stdout);
            saveReport();

        } else if (choice == 2) {
            viewHistory();

        } else if (choice == 0) {
            printf("Exiting program.\n");
            break;

        } else {
            printf("Invalid choice.\n");
        }
    }

    return 0;
}
