# Smart Parking Management System — Kigali City

An in-memory C++ console application that replaces the manual ticket-based
parking process with real-time slot allocation, automatic fee calculation and
operational reporting. **No database** — everything lives in memory using
standard C++ data structures.

---

## 1. How to Compile and Run

Requires a C++17 compiler (g++ / clang / MSVC).

### Linux / macOS
```bash
g++ -std=c++17 -O2 -o parking main.cpp
./parking
```

### Windows (MinGW g++)
```powershell
g++ -std=c++17 -O2 -o parking.exe main.cpp
.\parking.exe
```

### Windows (MSVC / Developer Command Prompt)
```powershell
cl /std:c++17 /EHsc main.cpp
.\main.exe
```

When the program starts it shows a welcome banner with the current prices and
the main menu. Type the number of an option and press **Enter**.

---

## 2. Default Parking Rates

| Vehicle type | Rate (RWF / hour) |
|--------------|-------------------|
| Motorcycle   | 500               |
| Car          | 1,000             |
| Truck        | 2,000 *(default chosen for trucks — not fixed by the brief)* |

**Billing rules**
- Fees are calculated **only when a vehicle checks out**, using the **current
  active price** at that moment.
- A partial hour is billed as a **full hour**: 15 min → 1 hour,
  1 h 20 → 2 hours. Any stay is billed as **at least 1 hour**.
- Changing a price (option 6) affects **future** checkouts only. Completed
  transactions keep a snapshot of the rate they used and are never altered.

---

## 3. How to Use the Menu Options

This is the menu the program prints:

```
   Parking spaces
      1.  Add a parking space
      2.  Remove a parking space
      3.  View all parking spaces

   Vehicles
      4.  Park a vehicle
      5.  Check out a vehicle  (calculate fee)

   Pricing & reports
      6.  Change parking prices
      7.  Available spaces
      8.  Vehicles currently parked
      9.  Parking history
     10.  Today's earnings

      0.  Exit
```

| Option | What it does | What it asks you for |
|--------|--------------|----------------------|
| **1. Add a parking space** | Creates a new space, marked Available | Space number (unique), vehicle type (1=Motorcycle, 2=Car, 3=Truck), zone |
| **2. Remove a parking space** | Deletes a space (only if no vehicle is parked there) | Space number |
| **3. View all parking spaces** | Lists every space with its type, zone and status | — |
| **4. Park a vehicle** | Validates the plate and auto-assigns the first free space of the right type; records entry time | Plate number, vehicle type |
| **5. Check out a vehicle** | Releases the space, calculates the fee and prints a receipt | Plate number, minutes parked (`0` = use the real clock) |
| **6. Change parking prices** | Updates the hourly price for one vehicle type | Vehicle type, new price |
| **7. Available spaces** | Lists only the spaces that are currently free | — |
| **8. Vehicles currently parked** | Lists vehicles in the lot with their space and entry time | — |
| **9. Parking history** | Lists every completed transaction (plate, hours, price, amount paid) | — |
| **10. Today's earnings** | Shows totals per vehicle type and the grand total | — |
| **0. Exit** | Closes the program | — |

### Plate-number rules
When you park or check out a vehicle the plate is validated and tidied up:
- Letters are upper-cased and spaces removed, so `rab 123 a` and `RAB123A`
  are treated as the **same** vehicle.
- A valid plate is **4–10 characters**, **letters and digits only**, and must
  contain **at least one letter and one digit**.
- Invalid input is rejected with a reason and asked again; pressing **Enter on
  an empty line cancels** the action.

### Note on checkout time
Checkout normally uses the real clock. So you can demonstrate the hourly
billing without waiting, option 5 asks **"Minutes parked"** — type a number of
minutes to record a specific stay, or type **0** to use the real clock.

---

## 4. Quick Example

```
1   -> add space:   number 1, type 2 (Car), zone ZoneA
4   -> park:        plate RAB123A, type 2 (Car)
8   -> see the car parked in space 1
5   -> check out:   plate RAB123A, minutes 80
        => 1 h 20 min billed as 2 hours x 1000 = 2000 RWF
10  -> today's earnings shows 1 car, 2000 RWF total
0   -> exit
```

Other cases worth trying:
- Park the same plate twice → refused ("already parked").
- Park a type with no free space → refused gracefully ("no space available").
- Change the Car price (option 6), then check out a different car → the new
  price applies, while the earlier receipt stays at 2000 RWF.

---

## 5. Data Structures Used (brief)

| Data | Structure | Why |
|------|-----------|-----|
| Parking spaces | `unordered_map<int, ParkingSlot>` | O(1) lookup/insert/delete by unique space number |
| Parked vehicles | `unordered_map<string, unique_ptr<Vehicle>>` | O(1) "already parked?" check and O(1) checkout by plate |
| History | `vector<ParkingRecord>` | append-only log, fast traversal for reports |
| Prices | `unordered_map<VehicleType, double>` | O(1) price get/update; copied into each receipt |

A full architecture write-up and diagram are in **ARCHITECTURE.md** and
**architecture.png**.
