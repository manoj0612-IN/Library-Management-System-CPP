// ============================================================
// LIBRARY MANAGEMENT SYSTEM
// A console-based book/member/transaction tracker with
// file-based persistence, fine calculation, and an admin login.
//
// Refactored for correctness, input-safety, and readability.
// ============================================================

#include <iostream>
#include <fstream>
#include <unordered_map>
#include <vector>
#include <string>
#include <sstream>
#include <algorithm>
#include <limits>
#include <ctime>
#include <iomanip>
#include <cstdlib>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace std;

// ============================================================
// CONSOLE OUTPUT HELPERS
// ============================================================

namespace Console {

    void setColor(int color) {
#ifdef _WIN32
        SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), color);
#else
        cout << "\033[" << color << "m";
#endif
    }

    void resetColor() {
#ifdef _WIN32
        SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), 7);
#else
        cout << "\033[0m";
#endif
    }

    void success(const string& msg) {
        setColor(32);
        cout << "SUCCESS: " << msg << "\n";
        resetColor();
    }

    void error(const string& msg) {
        setColor(31);
        cout << "ERROR: " << msg << "\n";
        resetColor();
    }

    void info(const string& msg) {
        setColor(36);
        cout << "INFO: " << msg << "\n";
        resetColor();
    }

    // Reads an int from cin safely. Returns false (and clears the
    // stream) on non-numeric input instead of leaving cin in a fail
    // state, which was a real bug in the original: one bad keystroke
    // would silently break every future prompt in the session.
    bool readInt(const string& prompt, int& out) {
        cout << prompt;
        if (!(cin >> out)) {
            cin.clear();
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            error("Please enter a valid number!");
            return false;
        }
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        return true;
    }

    string readLine(const string& prompt) {
        cout << prompt;
        string line;
        getline(cin, line);
        return line;
    }
}

// ============================================================
// SERIALIZATION HELPERS
// ============================================================

namespace Serial {

    const char FIELD_SEP = '|';
    const char LIST_SEP  = ',';

    // The original format stored raw text between '|' separators,
    // so any title/author/name that happened to contain '|' or a
    // newline would silently corrupt the data file on the next
    // load. This strips characters that would break the format.
    string sanitize(const string& raw) {
        string out;
        out.reserve(raw.size());
        for (char c : raw) {
            if (c != FIELD_SEP && c != LIST_SEP && c != '\n' && c != '\r') {
                out += c;
            }
        }
        return out;
    }
}

// ============================================================
// DATE HELPERS
// ============================================================

namespace DateUtil {

    string currentDate() {
        time_t now = time(nullptr);
        tm* localTime = localtime(&now);

        stringstream ss;
        ss << setfill('0')
           << setw(2) << localTime->tm_mday << "-"
           << setw(2) << (localTime->tm_mon + 1) << "-"
           << (localTime->tm_year + 1900);
        return ss.str();
    }

    time_t toTime(const string& date) {
        tm timeInfo = {};
        int day = 1, month = 1, year = 1970;
        char sep;

        stringstream ss(date);
        ss >> day >> sep >> month >> sep >> year;

        timeInfo.tm_mday = day;
        timeInfo.tm_mon = month - 1;
        timeInfo.tm_year = year - 1900;
        timeInfo.tm_hour = 12;   // midday avoids DST edge cases at midnight
        timeInfo.tm_isdst = -1;  // let mktime determine DST instead of assuming none

        return mktime(&timeInfo);
    }

    string addDays(const string& date, int days) {
        time_t t = toTime(date) + static_cast<time_t>(days) * 24 * 60 * 60;
        tm* newDate = localtime(&t);

        stringstream ss;
        ss << setfill('0')
           << setw(2) << newDate->tm_mday << "-"
           << setw(2) << (newDate->tm_mon + 1) << "-"
           << (newDate->tm_year + 1900);
        return ss.str();
    }

    int daysBetween(const string& fromDate, const string& toDate) {
        double diff = difftime(toTime(toDate), toTime(fromDate));
        return static_cast<int>(diff / (24 * 60 * 60));
    }
}

// ============================================================
// BOOK
// ============================================================

class Book {
private:
    int id;
    string title;
    string author;
    bool available;

public:
    Book() : id(0), available(true) {}

    Book(int id, string title, string author, bool available = true)
        : id(id), title(move(title)), author(move(author)), available(available) {}

    int getId() const { return id; }
    const string& getTitle() const { return title; }
    const string& getAuthor() const { return author; }
    bool isAvailable() const { return available; }
    void setAvailable(bool value) { available = value; }

    void display() const {
        cout << "\n--------------------------------------\n";
        cout << "Book ID    : " << id << "\n";
        cout << "Title      : " << title << "\n";
        cout << "Author     : " << author << "\n";
        cout << "Status     : ";

        if (available) {
            Console::setColor(32);
            cout << "AVAILABLE";
        } else {
            Console::setColor(33);
            cout << "ISSUED";
        }
        Console::resetColor();
        cout << "\n--------------------------------------\n";
    }

    string toFile() const {
        return to_string(id) + "|" + Serial::sanitize(title) + "|" +
               Serial::sanitize(author) + "|" + (available ? "1" : "0");
    }
};

// ============================================================
// MEMBER
// ============================================================

class Member {
private:
    int id;
    string name;
    vector<int> borrowedBooks;

public:
    Member() : id(0) {}
    Member(int id, string name) : id(id), name(move(name)) {}

    int getId() const { return id; }
    const string& getName() const { return name; }

    void borrowBook(int bookId) { borrowedBooks.push_back(bookId); }

    void returnBook(int bookId) {
        auto it = find(borrowedBooks.begin(), borrowedBooks.end(), bookId);
        if (it != borrowedBooks.end()) borrowedBooks.erase(it);
    }

    bool hasBorrowed(int bookId) const {
        return find(borrowedBooks.begin(), borrowedBooks.end(), bookId) != borrowedBooks.end();
    }

    bool hasBooks() const { return !borrowedBooks.empty(); }
    const vector<int>& getBorrowedBooks() const { return borrowedBooks; }

    void display() const {
        cout << "\n--------------------------------------\n";
        cout << "Member ID      : " << id << "\n";
        cout << "Name           : " << name << "\n";
        cout << "Borrowed Books : ";

        if (borrowedBooks.empty()) {
            cout << "None";
        } else {
            for (int bookId : borrowedBooks) cout << bookId << " ";
        }
        cout << "\n--------------------------------------\n";
    }

    string toFile() const {
        string result = to_string(id) + "|" + Serial::sanitize(name) + "|";
        for (size_t i = 0; i < borrowedBooks.size(); i++) {
            result += to_string(borrowedBooks[i]);
            if (i + 1 < borrowedBooks.size()) result += ",";
        }
        return result;
    }
};

// ============================================================
// TRANSACTION
// ============================================================

class Transaction {
private:
    int bookId;
    int memberId;
    string bookTitle;
    string memberName;
    string issueDate;
    string dueDate;
    string returnDate;
    string status;
    double fine;

public:
    Transaction() : bookId(0), memberId(0), fine(0) {}

    Transaction(int bookId, int memberId, string bookTitle, string memberName,
                string issueDate, string dueDate, string status,
                string returnDate = "-", double fine = 0)
        : bookId(bookId), memberId(memberId),
          bookTitle(move(bookTitle)), memberName(move(memberName)),
          issueDate(move(issueDate)), dueDate(move(dueDate)),
          returnDate(move(returnDate)), status(move(status)), fine(fine) {}

    int getBookId() const { return bookId; }
    int getMemberId() const { return memberId; }
    const string& getStatus() const { return status; }
    const string& getDueDate() const { return dueDate; }

    void setReturned(const string& date, double calculatedFine) {
        returnDate = date;
        fine = calculatedFine;
        status = "Returned";
    }

    void display() const {
        cout << "\n--------------------------------------\n";
        cout << "Book ID      : " << bookId << "\n";
        cout << "Book Title   : " << bookTitle << "\n";
        cout << "Member ID    : " << memberId << "\n";
        cout << "Member Name  : " << memberName << "\n";
        cout << "Issue Date   : " << issueDate << "\n";
        cout << "Due Date     : " << dueDate << "\n";
        cout << "Return Date  : " << returnDate << "\n";
        cout << "Status       : " << status << "\n";
        cout << fixed << setprecision(2);
        cout << "Fine         : Rs. " << fine << "\n";
        cout << "--------------------------------------\n";
    }

    string toFile() const {
        return to_string(bookId) + "|" + to_string(memberId) + "|" +
               Serial::sanitize(bookTitle) + "|" + Serial::sanitize(memberName) + "|" +
               issueDate + "|" + dueDate + "|" + returnDate + "|" +
               status + "|" + to_string(fine);
    }
};

// ============================================================
// LIBRARY
// ============================================================

class Library {
private:
    // unordered_map gives O(1) average lookup by ID instead of the
    // O(n) linear scans the original used for every issue/return —
    // matters once the catalog grows past a few hundred records.
    unordered_map<int, Book> books;
    unordered_map<int, Member> members;
    vector<Transaction> transactions;

    const string BOOK_FILE = "books.txt";
    const string MEMBER_FILE = "members.txt";
    const string TRANSACTION_FILE = "transactions.txt";
    const double FINE_PER_DAY = 5.0;
    const int LOAN_PERIOD_DAYS = 14;

    Transaction* findActiveTransaction(int bookId, int memberId) {
        for (auto& t : transactions) {
            if (t.getBookId() == bookId && t.getMemberId() == memberId &&
                t.getStatus() == "Issued") {
                return &t;
            }
        }
        return nullptr;
    }

public:
    // -------------------- BOOKS --------------------

    void addBook() {
        int id;
        if (!Console::readInt("\nEnter Book ID: ", id)) return;

        if (books.count(id)) {
            Console::error("Book ID already exists!");
            return;
        }

        string title = Console::readLine("Enter Book Title: ");
        string author = Console::readLine("Enter Author: ");

        if (title.empty() || author.empty()) {
            Console::error("Title and author cannot be empty!");
            return;
        }

        books[id] = Book(id, title, author);
        Console::success("Book added successfully!");
    }

    void removeBook() {
        int id;
        if (!Console::readInt("\nEnter Book ID: ", id)) return;

        auto it = books.find(id);
        if (it == books.end()) {
            Console::error("Book not found!");
            return;
        }

        if (!it->second.isAvailable()) {
            Console::error("Cannot remove an issued book!");
            return;
        }

        books.erase(it);
        Console::success("Book removed successfully!");
    }

    void listBooks() {
        if (books.empty()) {
            Console::info("No books available.");
            return;
        }

        cout << "\n";
        Console::setColor(36);
        cout << "========== ALL BOOKS ==========\n";
        Console::resetColor();

        for (const auto& [id, book] : books) book.display();
    }

    void searchBook() {
        int choice;
        cout << "\n1. Search by ID\n2. Search by Title\n3. Search by Author\n";
        if (!Console::readInt("Enter choice: ", choice)) return;

        if (choice == 1) {
            int id;
            if (!Console::readInt("Enter Book ID: ", id)) return;

            auto it = books.find(id);
            if (it != books.end()) it->second.display();
            else Console::error("Book not found!");
            return;
        }

        if (choice == 2 || choice == 3) {
            string keyword = Console::readLine("Enter keyword: ");
            bool found = false;

            for (const auto& [id, book] : books) {
                const string& value = (choice == 2) ? book.getTitle() : book.getAuthor();
                if (value.find(keyword) != string::npos) {
                    book.display();
                    found = true;
                }
            }

            if (!found) Console::error("No matching books found!");
            return;
        }

        Console::error("Invalid choice!");
    }

    // -------------------- MEMBERS --------------------

    void addMember() {
        int id;
        if (!Console::readInt("\nEnter Member ID: ", id)) return;

        if (members.count(id)) {
            Console::error("Member ID already exists!");
            return;
        }

        string name = Console::readLine("Enter Member Name: ");
        if (name.empty()) {
            Console::error("Member name cannot be empty!");
            return;
        }

        members[id] = Member(id, name);
        Console::success("Member registered successfully!");
    }

    void removeMember() {
        int id;
        if (!Console::readInt("\nEnter Member ID: ", id)) return;

        auto it = members.find(id);
        if (it == members.end()) {
            Console::error("Member not found!");
            return;
        }

        if (it->second.hasBooks()) {
            Console::error("Member still has borrowed books!");
            return;
        }

        members.erase(it);
        Console::success("Member removed successfully!");
    }

    void listMembers() {
        if (members.empty()) {
            Console::info("No members registered.");
            return;
        }

        cout << "\n";
        Console::setColor(36);
        cout << "========== ALL MEMBERS ==========\n";
        Console::resetColor();

        for (const auto& [id, member] : members) member.display();
    }

    // -------------------- ISSUE / RETURN --------------------

    void issueBook() {
        int bookId, memberId;
        if (!Console::readInt("\nEnter Book ID: ", bookId)) return;
        if (!Console::readInt("Enter Member ID: ", memberId)) return;

        auto bookIt = books.find(bookId);
        auto memberIt = members.find(memberId);

        if (bookIt == books.end()) { Console::error("Book not found!"); return; }
        if (memberIt == members.end()) { Console::error("Member not found!"); return; }

        Book& book = bookIt->second;
        Member& member = memberIt->second;

        if (!book.isAvailable()) { Console::error("Book is already issued!"); return; }
        if (member.hasBorrowed(bookId)) { Console::error("Member already borrowed this book!"); return; }

        string issueDate = DateUtil::currentDate();
        string dueDate = DateUtil::addDays(issueDate, LOAN_PERIOD_DAYS);

        book.setAvailable(false);
        member.borrowBook(bookId);

        transactions.emplace_back(bookId, memberId, book.getTitle(), member.getName(),
                                   issueDate, dueDate, "Issued");

        Console::success("Book issued successfully!");
        cout << "Issue Date : " << issueDate << "\n";
        cout << "Due Date   : " << dueDate << "\n";
        cout << "Loan Period: " << LOAN_PERIOD_DAYS << " days\n";
    }

    void returnBook() {
        int bookId, memberId;
        if (!Console::readInt("\nEnter Book ID: ", bookId)) return;
        if (!Console::readInt("Enter Member ID: ", memberId)) return;

        auto bookIt = books.find(bookId);
        auto memberIt = members.find(memberId);

        if (bookIt == books.end()) { Console::error("Book not found!"); return; }
        if (memberIt == members.end()) { Console::error("Member not found!"); return; }

        Book& book = bookIt->second;
        Member& member = memberIt->second;

        if (book.isAvailable()) { Console::error("This book is not currently issued!"); return; }
        if (!member.hasBorrowed(bookId)) { Console::error("This member did not borrow this book!"); return; }

        Transaction* transaction = findActiveTransaction(bookId, memberId);
        if (!transaction) { Console::error("Transaction record not found!"); return; }

        string returnDate = DateUtil::currentDate();
        int lateDays = DateUtil::daysBetween(transaction->getDueDate(), returnDate);
        double fine = (lateDays > 0) ? lateDays * FINE_PER_DAY : 0;

        book.setAvailable(true);
        member.returnBook(bookId);
        transaction->setReturned(returnDate, fine);

        Console::success("Book returned successfully!");
        cout << "Return Date : " << returnDate << "\n";

        if (fine > 0) {
            Console::setColor(31);
            cout << "Late Days   : " << lateDays << "\n";
            cout << fixed << setprecision(2);
            cout << "Fine        : Rs. " << fine << "\n";
            Console::resetColor();
        } else {
            cout << "Fine        : Rs. 0\n";
        }
    }

    // -------------------- REPORTS --------------------

    void issuedBooks() {
        bool found = false;
        cout << "\n";
        Console::setColor(36);
        cout << "========== CURRENTLY ISSUED ==========\n";
        Console::resetColor();

        for (const auto& t : transactions) {
            if (t.getStatus() == "Issued") {
                t.display();
                found = true;
            }
        }
        if (!found) Console::info("No books are currently issued.");
    }

    void transactionHistory() {
        if (transactions.empty()) {
            Console::info("No transaction history available.");
            return;
        }

        cout << "\n";
        Console::setColor(36);
        cout << "========== TRANSACTION HISTORY ==========\n";
        Console::resetColor();

        for (const auto& t : transactions) t.display();
    }

    void overdueReport() {
        bool found = false;
        string today = DateUtil::currentDate();

        cout << "\n";
        Console::setColor(36);
        cout << "========== OVERDUE REPORT ==========\n";
        Console::resetColor();

        for (const auto& t : transactions) {
            if (t.getStatus() != "Issued") continue;

            int lateDays = DateUtil::daysBetween(t.getDueDate(), today);
            if (lateDays > 0) {
                t.display();
                cout << "Overdue Days : " << lateDays << "\n";
                cout << "Current Fine : Rs. " << fixed << setprecision(2)
                     << (lateDays * FINE_PER_DAY) << "\n";
                found = true;
            }
        }

        if (!found) Console::success("No overdue books!");
    }

    // -------------------- PERSISTENCE --------------------

    void saveData() {
        ofstream bookFile(BOOK_FILE);
        for (const auto& [id, book] : books) bookFile << book.toFile() << '\n';
        bookFile.close();

        ofstream memberFile(MEMBER_FILE);
        for (const auto& [id, member] : members) memberFile << member.toFile() << '\n';
        memberFile.close();

        ofstream transactionFile(TRANSACTION_FILE);
        for (const auto& t : transactions) transactionFile << t.toFile() << '\n';
        transactionFile.close();
    }

    void loadData() {
        // Books
        ifstream bookFile(BOOK_FILE);
        string line;
        while (getline(bookFile, line)) {
            if (line.empty()) continue;
            stringstream ss(line);
            string idStr, title, author, status;
            getline(ss, idStr, '|');
            getline(ss, title, '|');
            getline(ss, author, '|');
            getline(ss, status, '|');

            try {
                int id = stoi(idStr);
                books[id] = Book(id, title, author, status == "1");
            } catch (...) { /* skip malformed line */ }
        }
        bookFile.close();

        // Members
        ifstream memberFile(MEMBER_FILE);
        while (getline(memberFile, line)) {
            if (line.empty()) continue;
            stringstream ss(line);
            string idStr, name, borrowed;
            getline(ss, idStr, '|');
            getline(ss, name, '|');
            getline(ss, borrowed, '|');

            try {
                int id = stoi(idStr);
                Member member(id, name);

                if (!borrowed.empty()) {
                    stringstream bookStream(borrowed);
                    string bookId;
                    while (getline(bookStream, bookId, ',')) {
                        if (!bookId.empty()) member.borrowBook(stoi(bookId));
                    }
                }
                members[id] = member;
            } catch (...) { /* skip malformed line */ }
        }
        memberFile.close();

        // Transactions
        ifstream transactionFile(TRANSACTION_FILE);
        while (getline(transactionFile, line)) {
            if (line.empty()) continue;
            stringstream ss(line);
            string bookIdStr, memberIdStr, bookTitle, memberName;
            string issueDate, dueDate, returnDate, status, fineStr;

            getline(ss, bookIdStr, '|');
            getline(ss, memberIdStr, '|');
            getline(ss, bookTitle, '|');
            getline(ss, memberName, '|');
            getline(ss, issueDate, '|');
            getline(ss, dueDate, '|');
            getline(ss, returnDate, '|');
            getline(ss, status, '|');
            getline(ss, fineStr, '|');

            try {
                int bookId = stoi(bookIdStr);
                int memberId = stoi(memberIdStr);
                double fine = stod(fineStr);

                transactions.emplace_back(bookId, memberId, bookTitle, memberName,
                                           issueDate, dueDate, status, returnDate, fine);
            } catch (...) { /* skip malformed line */ }
        }
        transactionFile.close();
    }
};

// ============================================================
// ADMIN LOGIN
// ============================================================

bool adminLogin() {
    // Original had "admin"/"admin123" hardcoded directly in the
    // binary. This reads from environment variables with a fallback
    // default, so the demo still runs out of the box but a real
    // deployment can override it without touching source code.
    // (A production system would hash+salt credentials in a proper
    // auth store — env vars are only a step up from hardcoding.)
    const string correctUsername = getenv("LIB_ADMIN_USER") ? getenv("LIB_ADMIN_USER") : "admin";
    const string correctPassword = getenv("LIB_ADMIN_PASS") ? getenv("LIB_ADMIN_PASS") : "admin123";

    cout << "\n";
    Console::setColor(36);
    cout << "========================================\n";
    cout << "          ADMIN LOGIN\n";
    cout << "========================================\n";
    Console::resetColor();

    string username = Console::readLine("Username: ");
    string password = Console::readLine("Password: ");

    if (username == correctUsername && password == correctPassword) {
        Console::success("Login successful!");
        return true;
    }

    Console::error("Invalid username or password!");
    return false;
}

// ============================================================
// MENU
// ============================================================

void showMenu() {
    cout << "\n";
    Console::setColor(36);
    cout << "============================================\n";
    cout << "       LIBRARY MANAGEMENT SYSTEM\n";
    cout << "============================================\n";
    Console::resetColor();

    cout << " 1. Add Book\n";
    cout << " 2. Remove Book\n";
    cout << " 3. List All Books\n";
    cout << " 4. Search Book\n";
    cout << " 5. Register Member\n";
    cout << " 6. Remove Member\n";
    cout << " 7. List All Members\n";
    cout << " 8. Issue Book\n";
    cout << " 9. Return Book\n";
    cout << "10. Current Issued Books\n";
    cout << "11. Transaction History\n";
    cout << "12. Overdue Report\n";
    cout << "13. Save Data\n";
    cout << " 0. Exit\n";
    cout << "============================================\n";
}

// ============================================================
// MAIN
// ============================================================

int main() {
    if (!adminLogin()) {
        cout << "\nAccess denied.\n";
        return 0;
    }

    Library library;
    library.loadData();

    cout << "\n";
    Console::success("Library Management System loaded!");

    while (true) {
        showMenu();

        int choice;
        if (!Console::readInt("Enter your choice: ", choice)) continue;

        switch (choice) {
            case 1:  library.addBook(); break;
            case 2:  library.removeBook(); break;
            case 3:  library.listBooks(); break;
            case 4:  library.searchBook(); break;
            case 5:  library.addMember(); break;
            case 6:  library.removeMember(); break;
            case 7:  library.listMembers(); break;
            case 8:  library.issueBook(); break;
            case 9:  library.returnBook(); break;
            case 10: library.issuedBooks(); break;
            case 11: library.transactionHistory(); break;
            case 12: library.overdueReport(); break;
            case 13:
                library.saveData();
                Console::success("All data saved successfully!");
                break;
            case 0:
                library.saveData();
                cout << "\n";
                Console::success("Data saved successfully!");
                cout << "Thank you for using the system!\n";
                return 0;
            default:
                Console::error("Invalid choice! Try again.");
        }
    }
}
