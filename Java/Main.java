
import java.io.*;
import java.nio.file.*;
import java.time.LocalDateTime;
import java.util.*;

public class Main {

    static final String BASE = System.getProperty("user.dir");
    static final String DATASET = BASE + File.separator + "Dataset"
            + File.separator + "library_records.csv";
    static final String REPORT_DIR = BASE + File.separator + "Reports";
    static final String HISTORY_DIR = BASE + File.separator + "History";

    static final int CURRENT_YEAR = 2026;
    static final double THRESHOLD = 0.70;

    static class Book {
        String[] fields;

        Book(String[] values) {
            fields = new String[8];

            for (int i = 0; i < 8; i++) {
                fields[i] = i < values.length ? values[i].trim() : "";
            }
        }

        String get(int index) {
            return fields[index];
        }
    }

    static class NearPair {
        int first;
        int second;
        double score;

        NearPair(int first, int second, double score) {
            this.first = first;
            this.second = second;
            this.score = score;
        }
    }

    static class Conflict {
        String isbn;
        List<Integer> indices;

        Conflict(String isbn, List<Integer> indices) {
            this.isbn = isbn;
            this.indices = indices;
        }
    }

    static String normalize(String value) {
        return value.trim().toLowerCase().replaceAll("\\s+", " ");
    }

    static String cleanISBN(String value) {
        return value.toUpperCase().replaceAll("[-\\s]", "");
    }

    static boolean validISBN(String value) {
        String isbn = cleanISBN(value);

        if (isbn.matches("[0-9]{13}")) {
            int total = 0;

            for (int i = 0; i < 12; i++) {
                int digit = isbn.charAt(i) - '0';
                total += digit * (i % 2 == 0 ? 1 : 3);
            }

            return (10 - total % 10) % 10 ==
                    isbn.charAt(12) - '0';
        }

        if (isbn.matches("[0-9]{9}[0-9X]")) {
            int total = 0;

            for (int i = 0; i < 10; i++) {
                char ch = isbn.charAt(i);
                int valueDigit = ch == 'X' ? 10 : ch - '0';
                total += valueDigit * (10 - i);
            }

            return total % 11 == 0;
        }

        return false;
    }

    static Set<String> tokenize(String text) {
        Set<String> words = new HashSet<>();

        String[] parts = normalize(text).split("[^a-z0-9]+");

        for (String part : parts) {
            if (!part.isEmpty()) {
                words.add(part);
            }
        }

        return words;
    }

    static double jaccard(String first, String second) {
        Set<String> a = tokenize(first);
        Set<String> b = tokenize(second);

        Set<String> intersection = new HashSet<>(a);
        intersection.retainAll(b);

        Set<String> union = new HashSet<>(a);
        union.addAll(b);

        if (union.isEmpty()) {
            return 1.0;
        }

        return (double) intersection.size() / union.size();
    }

    static List<Book> loadRecords(String path) throws IOException {
        List<Book> books = new ArrayList<>();

        try (BufferedReader reader = Files.newBufferedReader(
                Paths.get(path))) {

            String line = reader.readLine();

            if (line == null) {
                return books;
            }

            while ((line = reader.readLine()) != null) {
                String[] values = line.split(",", -1);
                books.add(new Book(values));
            }
        }

        return books;
    }

    static List<String> validate(Book book) {
        List<String> issues = new ArrayList<>();

        String[] names = {
            "Book ID", "Title", "Author", "ISBN",
            "Publisher", "Year", "Category", "Edition"
        };

        for (int i = 0; i < 8; i++) {
            if (book.get(i).isEmpty()) {
                issues.add("Missing " + names[i]);
            }
        }

        if (!book.get(3).isEmpty() && !validISBN(book.get(3))) {
            issues.add("Invalid ISBN checksum or format");
        }

        if (!book.get(5).isEmpty()) {
            try {
                int year = Integer.parseInt(book.get(5));

                if (year < 1450 || year > CURRENT_YEAR) {
                    issues.add("Publication year outside allowed range");
                }
            } catch (NumberFormatException error) {
                issues.add("Publication year is not numeric");
            }
        }

        if (!book.get(7).isEmpty()) {
            try {
                if (Integer.parseInt(book.get(7)) < 1) {
                    issues.add("Edition must be positive");
                }
            } catch (NumberFormatException error) {
                issues.add("Edition must be numeric");
            }
        }

        return issues;
    }

    static List<List<Integer>> exactDuplicates(List<Book> books) {
        Map<String, List<Integer>> groups = new HashMap<>();

        for (int i = 0; i < books.size(); i++) {
            Book book = books.get(i);

            String key = normalize(book.get(1)) + "|"
                    + normalize(book.get(2)) + "|"
                    + cleanISBN(book.get(3));

            groups.computeIfAbsent(key, k -> new ArrayList<>()).add(i);
        }

        List<List<Integer>> result = new ArrayList<>();

        for (List<Integer> group : groups.values()) {
            if (group.size() > 1) {
                result.add(group);
            }
        }

        return result;
    }

    static List<NearPair> nearDuplicates(List<Book> books) {
        List<NearPair> result = new ArrayList<>();

        for (int i = 0; i < books.size(); i++) {
            for (int j = i + 1; j < books.size(); j++) {
                Book a = books.get(i);
                Book b = books.get(j);

                if (a.get(1).isEmpty() || b.get(1).isEmpty()) {
                    continue;
                }

                double score = jaccard(a.get(1), b.get(1));

                boolean sameAuthor =
                        !a.get(2).isEmpty()
                        && normalize(a.get(2)).equals(normalize(b.get(2)));

                if (score >= THRESHOLD && sameAuthor) {
                    result.add(new NearPair(i, j, score));
                }
            }
        }

        return result;
    }

    static List<Conflict> detectConflicts(List<Book> books) {
        Map<String, List<Integer>> groups = new HashMap<>();

        for (int i = 0; i < books.size(); i++) {
            String isbn = cleanISBN(books.get(i).get(3));

            if (!isbn.isEmpty() && validISBN(isbn)) {
                groups.computeIfAbsent(isbn, k -> new ArrayList<>()).add(i);
            }
        }

        List<Conflict> result = new ArrayList<>();

        for (String isbn : groups.keySet()) {
            List<Integer> indices = groups.get(isbn);

            if (indices.size() < 2) {
                continue;
            }

            Set<String> titles = new HashSet<>();
            Set<String> authors = new HashSet<>();

            for (int index : indices) {
                titles.add(normalize(books.get(index).get(1)));
                authors.add(normalize(books.get(index).get(2)));
            }

            if (titles.size() > 1 || authors.size() > 1) {
                result.add(new Conflict(isbn, indices));
            }
        }

        return result;
    }

    static List<String> suggestions(Book book, List<String> issues) {
        List<String> result = new ArrayList<>();

        if (!book.get(1).isEmpty()
                && !book.get(1).equals(book.get(1).trim())) {
            result.add("Remove extra spaces from title");
        }

        if (!book.get(2).isEmpty()
                && !book.get(2).equals(book.get(2).trim())) {
            result.add("Remove extra spaces from author");
        }

        if (!book.get(1).isEmpty()
                && !book.get(1).equals(book.get(1).trim().toUpperCase())
                && !book.get(1).equals(book.get(1).trim().toLowerCase())) {
            result.add("Review title capitalization");
        }

        if (issues.contains("Missing Author")) {
            result.add("Enter missing author information");
        }

        if (issues.contains("Missing Title")) {
            result.add("Enter missing book title");
        }

        if (issues.contains("Missing Publisher")) {
            result.add("Enter publisher information");
        }

        if (issues.contains("Missing Year")) {
            result.add("Verify publication year");
        }

        if (issues.contains("Invalid ISBN checksum or format")) {
            result.add("Verify ISBN using the original book");
        }

        return result;
    }

    static String buildReport(List<Book> books) {
        List<List<String>> issues = new ArrayList<>();

        for (Book book : books) {
            issues.add(validate(book));
        }

        List<List<Integer>> exact = exactDuplicates(books);
        List<NearPair> near = nearDuplicates(books);
        List<Conflict> conflicts = detectConflicts(books);

        int[] penalties = new int[books.size()];

        for (int i = 0; i < books.size(); i++) {
            for (String issue : issues.get(i)) {
                if (issue.startsWith("Missing")) {
                    penalties[i] += 20;
                } else if (issue.startsWith("Invalid ISBN")) {
                    penalties[i] += 20;
                } else if (issue.startsWith("Publication year")) {
                    penalties[i] += 15;
                } else if (issue.startsWith("Edition")) {
                    penalties[i] += 10;
                }
            }
        }

        for (List<Integer> group : exact) {
            for (int index : group) {
                penalties[index] += 15;
            }
        }

        for (NearPair pair : near) {
            penalties[pair.first] += 10;
            penalties[pair.second] += 10;
        }

        for (Conflict conflict : conflicts) {
            for (int index : conflict.indices) {
                penalties[index] += 20;
            }
        }

        StringBuilder report = new StringBuilder();

        report.append("=======================================================\n");
        report.append("SMART DIGITAL LIBRARY RECORD VALIDATION REPORT\n");
        report.append("=======================================================\n");
        report.append("Generated: ").append(LocalDateTime.now()).append("\n");
        report.append("Total records: ").append(books.size()).append("\n");

        double totalScore = 0;

        report.append("\n1. RECORD VALIDATION\n");

        for (int i = 0; i < books.size(); i++) {
            Book book = books.get(i);
            int score = Math.max(0, 100 - penalties[i]);

            totalScore += score;

            report.append("\nBook ID: ").append(book.get(0)).append("\n");
            report.append("Title: ").append(book.get(1)).append("\n");
            report.append("Quality score: ").append(score).append("/100\n");

            if (issues.get(i).isEmpty()) {
                report.append("No basic validation errors\n");
            }

            for (String issue : issues.get(i)) {
                report.append("[ERROR] ").append(issue).append("\n");
            }

            for (String suggestion : suggestions(book, issues.get(i))) {
                report.append("[SUGGESTION] ").append(suggestion).append("\n");
            }
        }

        report.append("\n2. EXACT DUPLICATES\n");

        for (List<Integer> group : exact) {
            report.append("Duplicate candidates: ");

            for (int index : group) {
                report.append(books.get(index).get(0)).append(" ");
            }

            report.append("\n");
        }

        if (exact.isEmpty()) {
            report.append("No exact duplicate groups found.\n");
        }

        report.append("\n3. NEAR DUPLICATES\n");

        for (NearPair pair : near) {
            report.append(books.get(pair.first).get(0))
                    .append(" <-> ")
                    .append(books.get(pair.second).get(0))
                    .append(" | Similarity: ")
                    .append(String.format("%.2f%%", pair.score * 100))
                    .append("\n");
        }

        if (near.isEmpty()) {
            report.append("No near-duplicate pairs found.\n");
        }

        report.append("\n4. ISBN CONFLICTS\n");

        for (Conflict conflict : conflicts) {
            report.append("ISBN ").append(conflict.isbn).append(": ");

            for (int index : conflict.indices) {
                report.append(books.get(index).get(0)).append(" ");
            }

            report.append("\n");
        }

        if (conflicts.isEmpty()) {
            report.append("No ISBN conflicts found.\n");
        }

        double overall = books.isEmpty()
                ? 100.0 : totalScore / books.size();

        report.append("\n5. COLLECTION SUMMARY\n");
        report.append("Exact duplicate groups: ").append(exact.size()).append("\n");
        report.append("Near-duplicate pairs: ").append(near.size()).append("\n");
        report.append("ISBN conflict groups: ").append(conflicts.size()).append("\n");
        report.append(String.format("Overall quality score: %.2f/100\n", overall));

        String status = overall >= 85 ? "Good"
                : overall >= 60 ? "Needs improvement" : "Poor";

        report.append("Collection status: ").append(status).append("\n");
        report.append("=======================================================\n");

        return report.toString();
    }

    static void saveReport(String report) throws IOException {
        Files.createDirectories(Paths.get(REPORT_DIR));
        Files.createDirectories(Paths.get(HISTORY_DIR));

        String timestamp = LocalDateTime.now().toString()
                .replace(":", "-");

        String reportPath = REPORT_DIR + File.separator
                + "report_" + timestamp + ".txt";

        Files.write(Paths.get(reportPath), report.getBytes());

        String historyPath = HISTORY_DIR + File.separator
                + "validation_history.txt";

        Files.write(
                Paths.get(historyPath),
                ( "\n\nRun: " + timestamp + "\n" + report
                        .split("1. RECORD VALIDATION")[0] + "\n")
                        .getBytes(),
                StandardOpenOption.CREATE,
                StandardOpenOption.APPEND
        );

        System.out.println("Report saved: " + reportPath);
    }

    static void viewHistory() throws IOException {
        Path path = Paths.get(
                HISTORY_DIR, "validation_history.txt"
        );

        if (Files.exists(path)) {
            System.out.println(new String(Files.readAllBytes(path)));
        } else {
            System.out.println("No validation history available.");
        }
    }

    public static void main(String[] args) {
        Scanner scanner = new Scanner(System.in);

        while (true) {
            System.out.println("\n========================================");
            System.out.println("DIGITAL LIBRARY RECORD VALIDATOR");
            System.out.println("========================================");
            System.out.println("1. Validate library records");
            System.out.println("2. View validation history");
            System.out.println("0. Exit");
            System.out.print("Enter choice: ");

            String choice = scanner.nextLine().trim();

            try {
                if (choice.equals("1")) {
                    List<Book> books = loadRecords(DATASET);
                    String report = buildReport(books);

                    System.out.println("\n" + report);
                    saveReport(report);

                } else if (choice.equals("2")) {
                    viewHistory();

                } else if (choice.equals("0")) {
                    System.out.println("Exiting program.");
                    break;

                } else {
                    System.out.println("Invalid choice.");
                }

            } catch (IOException error) {
                System.out.println("File error: " + error.getMessage());
            }
        }

        scanner.close();
    }
}
