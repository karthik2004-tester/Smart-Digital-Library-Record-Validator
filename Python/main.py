
import csv
import os
import re
from datetime import datetime
from itertools import combinations

BASE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATASET = os.path.join(BASE, "Dataset", "library_records.csv")
REPORT_DIR = os.path.join(BASE, "Reports")
HISTORY_DIR = os.path.join(BASE, "History")

FIELDS = [
    "BookID", "Title", "Author", "ISBN",
    "Publisher", "Year", "Category", "Edition"
]

CURRENT_YEAR = 2026
SIMILARITY_THRESHOLD = 0.70


def normalize(value):
    return " ".join(value.strip().lower().split())


def clean_isbn(value):
    return re.sub(r"[-\s]", "", value.upper())


def valid_isbn(isbn):
    isbn = clean_isbn(isbn)

    if len(isbn) == 13 and isbn.isdigit():
        total = 0
        for i, digit in enumerate(isbn[:12]):
            total += int(digit) * (1 if i % 2 == 0 else 3)
        return (10 - total % 10) % 10 == int(isbn[12])

    if len(isbn) == 10:
        total = 0
        for i, char in enumerate(isbn):
            if i == 9 and char == "X":
                value = 10
            elif char.isdigit():
                value = int(char)
            else:
                return False
            total += value * (10 - i)
        return total % 11 == 0

    return False


def tokenize(text):
    return set(re.findall(r"[a-z0-9]+", normalize(text)))


def jaccard_similarity(first, second):
    a = tokenize(first)
    b = tokenize(second)

    if not a and not b:
        return 1.0

    union = a | b
    if not union:
        return 0.0

    return len(a & b) / len(union)


def load_records(path):
    if not os.path.isfile(path):
        raise FileNotFoundError("Dataset not found: " + path)

    records = []

    with open(path, "r", encoding="utf-8-sig", newline="") as file:
        reader = csv.DictReader(file)

        for row in reader:
            record = {}
            for field in FIELDS:
                record[field] = (row.get(field) or "").strip()
            records.append(record)

    return records


def validate_record(record):
    issues = []

    for field in ["BookID", "Title", "Author", "ISBN",
                  "Publisher", "Year", "Category", "Edition"]:
        if not record[field]:
            issues.append("Missing " + field)

    if record["ISBN"] and not valid_isbn(record["ISBN"]):
        issues.append("Invalid ISBN checksum or format")

    if record["Year"]:
        try:
            year = int(record["Year"])
            if year < 1450 or year > CURRENT_YEAR:
                issues.append("Publication year outside allowed range")
        except ValueError:
            issues.append("Publication year is not numeric")

    if record["Edition"]:
        try:
            if int(record["Edition"]) < 1:
                issues.append("Edition must be positive")
        except ValueError:
            issues.append("Edition must be numeric")

    return issues


def detect_exact_duplicates(records):
    groups = {}
    for index, record in enumerate(records):
        key = (
            normalize(record["Title"]),
            normalize(record["Author"]),
            clean_isbn(record["ISBN"])
        )
        groups.setdefault(key, []).append(index)

    return [indices for indices in groups.values() if len(indices) > 1]


def detect_near_duplicates(records):
    pairs = []

    for i, j in combinations(range(len(records)), 2):
        first = records[i]
        second = records[j]

        if not first["Title"] or not second["Title"]:
            continue

        score = jaccard_similarity(first["Title"], second["Title"])

        same_author = (
            normalize(first["Author"]) == normalize(second["Author"])
            and first["Author"] != ""
        )

        if score >= SIMILARITY_THRESHOLD and same_author:
            pairs.append((i, j, score))

    return pairs


def detect_conflicts(records):
    groups = {}

    for index, record in enumerate(records):
        isbn = clean_isbn(record["ISBN"])

        if isbn and valid_isbn(isbn):
            groups.setdefault(isbn, []).append(index)

    conflicts = []

    for isbn, indices in groups.items():
        if len(indices) < 2:
            continue

        titles = {normalize(records[i]["Title"]) for i in indices}
        authors = {normalize(records[i]["Author"]) for i in indices}

        if len(titles) > 1 or len(authors) > 1:
            conflicts.append((isbn, indices))

    return conflicts


def correction_suggestions(record, issues):
    suggestions = []

    if record["Title"] and record["Title"] != record["Title"].strip():
        suggestions.append("Remove extra spaces from title")

    if record["Author"] and record["Author"] != record["Author"].strip():
        suggestions.append("Remove extra spaces from author")

    if record["Title"] and record["Title"] != record["Title"].title():
        suggestions.append("Review title capitalization")

    if "Invalid ISBN checksum or format" in issues:
        suggestions.append("Verify ISBN against the original book")

    if "Missing Author" in issues or "Missing Author" in [
        issue.title() for issue in issues
    ]:
        suggestions.append("Enter the missing author information")

    if "Missing Author" in issues or "Missing author" in issues:
        suggestions.append("Enter the missing author information")

    if "Missing Title" in issues or "Missing title" in issues:
        suggestions.append("Enter the missing book title")

    if "Missing Publisher" in issues:
        suggestions.append("Enter the publisher information")

    if "Missing Year" in issues:
        suggestions.append("Verify and enter publication year")

    return list(dict.fromkeys(suggestions))


def calculate_scores(records, issues_by_record, exact_groups, near_pairs,
                     conflicts):
    penalties = [0] * len(records)

    for i, issues in enumerate(issues_by_record):
        for issue in issues:
            if issue.startswith("Missing"):
                penalties[i] += 20
            elif issue.startswith("Invalid ISBN"):
                penalties[i] += 20
            elif issue.startswith("Publication year"):
                penalties[i] += 15
            elif issue.startswith("Edition"):
                penalties[i] += 10

    for group in exact_groups:
        for i in group:
            penalties[i] += 15

    for i, j, score in near_pairs:
        penalties[i] += 10
        penalties[j] += 10

    for isbn, indices in conflicts:
        for i in indices:
            penalties[i] += 20

    scores = [max(0, 100 - value) for value in penalties]
    overall = sum(scores) / len(scores) if scores else 100

    return scores, overall


def build_report(records):
    issues = [validate_record(record) for record in records]

    exact = detect_exact_duplicates(records)
    near = detect_near_duplicates(records)
    conflicts = detect_conflicts(records)

    scores, overall = calculate_scores(
        records, issues, exact, near, conflicts
    )

    lines = []
    lines.append("=" * 65)
    lines.append("SMART DIGITAL LIBRARY RECORD VALIDATION REPORT")
    lines.append("=" * 65)
    lines.append("Generated: " + datetime.now().strftime("%Y-%m-%d %H:%M:%S"))
    lines.append("Total records: " + str(len(records)))

    lines.append("\n1. RECORD VALIDATION")
    lines.append("-" * 65)

    for i, record in enumerate(records):
        lines.append("\nBook ID: " + record["BookID"])
        lines.append("Title: " + record["Title"])
        lines.append("Quality score: " + str(scores[i]) + "/100")

        if issues[i]:
            for issue in issues[i]:
                lines.append("  [ERROR] " + issue)
        else:
            lines.append("  No basic validation errors")

        suggestions = correction_suggestions(record, issues[i])
        for suggestion in suggestions:
            lines.append("  [SUGGESTION] " + suggestion)

    lines.append("\n2. EXACT DUPLICATES")
    lines.append("-" * 65)

    if not exact:
        lines.append("No exact duplicate groups found.")

    for group in exact:
        ids = [records[i]["BookID"] for i in group]
        lines.append("Duplicate candidates: " + ", ".join(ids))

    lines.append("\n3. NEAR DUPLICATES")
    lines.append("-" * 65)

    if not near:
        lines.append("No near-duplicate pairs found.")

    for i, j, score in near:
        lines.append(
            records[i]["BookID"] + " <-> " + records[j]["BookID"]
            + " | Similarity: {:.2f}%".format(score * 100)
        )

    lines.append("\n4. ISBN CONFLICTS")
    lines.append("-" * 65)

    if not conflicts:
        lines.append("No ISBN conflicts found.")

    for isbn, indices in conflicts:
        ids = [records[i]["BookID"] for i in indices]
        lines.append("ISBN " + isbn + " | Records: " + ", ".join(ids))

    lines.append("\n5. COLLECTION SUMMARY")
    lines.append("-" * 65)
    lines.append("Exact duplicate groups: " + str(len(exact)))
    lines.append("Near-duplicate pairs: " + str(len(near)))
    lines.append("ISBN conflict groups: " + str(len(conflicts)))
    lines.append("Overall quality score: {:.2f}/100".format(overall))

    if overall >= 85:
        status = "Good"
    elif overall >= 60:
        status = "Needs improvement"
    else:
        status = "Poor"

    lines.append("Collection status: " + status)
    lines.append("=" * 65)

    return "\n".join(lines), scores, overall


def save_outputs(report):
    os.makedirs(REPORT_DIR, exist_ok=True)
    os.makedirs(HISTORY_DIR, exist_ok=True)

    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    report_path = os.path.join(REPORT_DIR, "report_" + timestamp + ".txt")
    history_path = os.path.join(HISTORY_DIR, "validation_history.txt")

    with open(report_path, "w", encoding="utf-8") as file:
        file.write(report)

    with open(history_path, "a", encoding="utf-8") as file:
        file.write(
            "\n\nRun: " + timestamp + "\n"
            + report.split("1. RECORD VALIDATION")[0]
        )

    return report_path


def main():
    while True:
        print("\n==============================================")
        print("DIGITAL LIBRARY RECORD VALIDATOR")
        print("==============================================")
        print("1. Validate library records")
        print("2. View validation history")
        print("0. Exit")

        choice = input("Enter choice: ").strip()

        if choice == "1":
            try:
                records = load_records(DATASET)
                report, scores, overall = build_report(records)

                print("\n" + report)

                path = save_outputs(report)
                print("\nReport saved:", path)

            except (OSError, csv.Error) as error:
                print("Error:", error)

        elif choice == "2":
            history_path = os.path.join(
                HISTORY_DIR, "validation_history.txt"
            )

            if os.path.isfile(history_path):
                with open(history_path, "r", encoding="utf-8") as file:
                    print(file.read())
            else:
                print("No validation history available.")

        elif choice == "0":
            print("Exiting program.")
            break

        else:
            print("Invalid choice. Try again.")


if __name__ == "__main__":
    main()
