#pragma once
#include "utils/Money.h"
#include <string>

// Plain data goes in a struct. Every id is 0 until the record is saved.

struct Product {
    int id = 0;
    std::string name, category;
    Money costPrice = 0;    // average cost of one unit in stock
    Money salePrice = 0;
    int stock = 0;
    int reorderLevel = 0;   // "low stock" when stock is at or below this
    bool isLowStock() const { return stock <= reorderLevel; }
    Money stockValue() const { return costPrice * stock; }
};

// Inheritance: customers, suppliers and employees are all people with
// contact details, so those fields are written only once.
class Person {
public:
    int id = 0;
    std::string name, phone, email;
    virtual ~Person() = default;
    virtual std::string kind() const = 0;            // each child must answer
    std::string label() const { return name + " (" + kind() + ")"; }
};

class Customer : public Person {
public:
    std::string address;
    std::string kind() const override { return "Customer"; }
};

class Supplier : public Person {
public:
    std::string address;
    std::string kind() const override { return "Supplier"; }
};

class Employee : public Person {
public:
    std::string role, joined;
    Money monthlySalary = 0;
    std::string kind() const override { return "Employee"; }
};

struct SaleLine {
    int productId = 0;
    int quantity = 0;
    std::string productName{};
    Money unitPrice = 0, unitCost = 0;
    Money net = 0;          // line total after its share of the bill discount
};
