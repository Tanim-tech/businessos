#pragma once
#include "services/InventoryService.h"

struct CustomerSummary {
    Customer customer;
    int purchases = 0;
    Money spent = 0;
    std::string lastPurchase, segment;
};
struct SupplierSummary { Supplier supplier; Money purchased = 0, paid = 0; Money due() const { return purchased - paid; } };
struct Purchase { std::string date, supplier, product; int quantity = 0; Money unitCost = 0, total = 0; };
struct Payment { std::string date, supplier; Money amount = 0; };
struct SalaryRecord { std::string month, paidDate, employee; Money amount = 0; };
struct AttendanceRow { int employeeId = 0; std::string name, status; int presentThisMonth = 0; };

class CustomerService {
public:
    explicit CustomerService(Database& db) : db_(db) {}
    int save(const Customer& c);                     // id 0 adds, otherwise updates
    void remove(int id);
    std::vector<CustomerSummary> list(const std::string& search, const std::string& today);
    static std::string segmentFor(int purchases, Money spent, const std::string& lastPurchase, const std::string& today);
private:
    Database& db_;
};

class SupplierService {
public:
    SupplierService(Database& db, InventoryService& inventory) : db_(db), inventory_(inventory) {}
    int save(const Supplier& s);
    void remove(int id);
    std::vector<SupplierSummary> list(const std::string& search = "");
    // Receives stock, updates the average cost and increases what we owe.
    void recordPurchase(int supplierId, int productId, int quantity, Money unitCost, const std::string& date);
    void pay(int supplierId, Money amount, const std::string& date);
    std::vector<Purchase> purchases();
    std::vector<Payment> payments();
private:
    Database& db_;
    InventoryService& inventory_;
    SupplierSummary summary(int id);
};

class EmployeeService {
public:
    explicit EmployeeService(Database& db) : db_(db) {}
    int save(const Employee& e);
    void remove(int id);
    std::vector<Employee> list(const std::string& search = "");
    void paySalary(int employeeId, const std::string& month, Money amount, const std::string& paidDate);
    std::vector<SalaryRecord> salaries();
    void markAttendance(int employeeId, const std::string& date, const std::string& status);
    std::vector<AttendanceRow> attendance(const std::string& date);
private:
    Database& db_;
};
