#pragma once
#include <stdexcept>

// Every error BusinessOS throws on purpose is an AppError, so the user
// interface can catch one type and show its message.
class AppError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// The user typed something that is not allowed.
class ValidationError : public AppError {
public:
    using AppError::AppError;
};

// SQLite could not do what we asked.
class DatabaseError : public AppError {
public:
    using AppError::AppError;
};
