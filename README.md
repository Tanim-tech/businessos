# BusinessOS: Smart Business Operations Management System

A desktop application for small businesses, written in C++17 with Qt 6 and SQLite.

![Dashboard with sample data](docs/screenshots/dashboard.png)

This is a learning project developed with AI assistance. All sample records are made up.

## Install and run (Windows)
1. Install Qt with the Qt Online Installer (https://www.qt.io/download-qt-installer). Select a
   **Qt 6 MinGW** kit; keep Qt Creator, CMake and Ninja selected.
2. Open `CMakeLists.txt` in Qt Creator and accept the suggested kit.
3. Press **Run** and choose the `BusinessOS` target.
4. Click **Load sample data** in the sidebar to try it.

SQLite is included in `third_party/`, so there is nothing else to install.
Windows builds have not been tested yet; the project was built and tested on Linux.

## Build on Linux (Ubuntu)
    sudo apt install g++ cmake qt6-base-dev
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    ./build/BusinessOS

## Run the tests
    ctest --test-dir build --output-on-failure

Without Qt, the logic and its tests still build: add `-DBUILD_GUI=OFF`.

## Your data
Stored in one SQLite file in your user data folder. To use a different file:
`BusinessOS path/to/shop.db`. Back up by copying the file while the program is closed.
`data/sample/products.csv` can be tried with **Inventory > Import CSV**.

## Documentation
[Features](docs/FEATURES.md), [Architecture](docs/ARCHITECTURE.md),
[Test cases](docs/TESTING.md), [Learning guide](docs/LEARNING_GUIDE.md)

## Third party
SQLite (public domain). Qt 6 is used under the LGPL; check its terms before selling a product.
