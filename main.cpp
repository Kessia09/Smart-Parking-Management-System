#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <ctime>
#include <cmath>
#include <limits>
#include <algorithm>
#include <sstream>
#include <cctype>

// -----------------------------------------------------------------------------
//  Vehicle type
// -----------------------------------------------------------------------------
enum class VehicleType { Motorcycle, Car, Truck };

static std::string typeToString(VehicleType t) {
    switch (t) {
        case VehicleType::Motorcycle: return "Motorcycle";
        case VehicleType::Car:        return "Car";
        case VehicleType::Truck:      return "Truck";
    }
    return "Unknown";
}

class Vehicle {
protected:
    std::string plate;     // unique plate number
    int         slotId;    // allocated slot
    std::time_t entryTime; // moment of entry

public:
    Vehicle(std::string plate_, int slotId_, std::time_t entry_)
        : plate(std::move(plate_)), slotId(slotId_), entryTime(entry_) {}

    virtual ~Vehicle() = default;

    // Polymorphic identity – overridden by each concrete vehicle.
    virtual VehicleType type() const = 0;
    std::string typeName() const { return typeToString(type()); }

    // Encapsulated accessors
    const std::string& getPlate() const { return plate; }
    int         getSlotId()   const { return slotId; }
    std::time_t getEntryTime() const { return entryTime; }
};

class Motorcycle : public Vehicle {
public:
    using Vehicle::Vehicle;
    VehicleType type() const override { return VehicleType::Motorcycle; }
};
class Car : public Vehicle {
public:
    using Vehicle::Vehicle;
    VehicleType type() const override { return VehicleType::Car; }
};
class Truck : public Vehicle {
public:
    using Vehicle::Vehicle;
    VehicleType type() const override { return VehicleType::Truck; }
};

// Factory – central place that maps an enum to a concrete polymorphic object.
static std::unique_ptr<Vehicle> makeVehicle(VehicleType t, const std::string& plate,
                                            int slotId, std::time_t entry) {
    switch (t) {
        case VehicleType::Motorcycle: return std::make_unique<Motorcycle>(plate, slotId, entry);
        case VehicleType::Car:        return std::make_unique<Car>(plate, slotId, entry);
        case VehicleType::Truck:      return std::make_unique<Truck>(plate, slotId, entry);
    }
    return nullptr;
}

// =============================================================================
//  Parking slot
// =============================================================================
class ParkingSlot {
    int         id;            // unique slot id
    VehicleType supportedType; // which vehicle type fits here
    std::string zone;          // physical location / zone
    bool        occupied;      // Available / Occupied
public:
    ParkingSlot() : id(0), supportedType(VehicleType::Car), occupied(false) {}
    ParkingSlot(int id_, VehicleType t_, std::string zone_)
        : id(id_), supportedType(t_), zone(std::move(zone_)), occupied(false) {}

    int         getId()            const { return id; }
    VehicleType getSupportedType() const { return supportedType; }
    const std::string& getZone()   const { return zone; }
    bool        isOccupied()       const { return occupied; }
    std::string statusText()       const { return occupied ? "Occupied" : "Available"; }

    void occupy()  { occupied = true; }
    void release() { occupied = false; }
};

struct ParkingRecord {
    std::string plate;
    VehicleType type;
    int         slotId;
    std::string zone;
    std::time_t entryTime;
    std::time_t exitTime;
    long        durationMinutes;
    long        billedHours;
    double      rateApplied;   // price/hour that was active at exit time
    double      fee;
};

class ParkingSystem {
    // --- DSA core containers -------------------------------------------------
    std::unordered_map<int, ParkingSlot>                  slots;     // id   -> slot
    std::unordered_map<std::string, std::unique_ptr<Vehicle>> active; // plate-> vehicle
    std::vector<ParkingRecord>                            history;   // completed tokens
    std::unordered_map<VehicleType, double>               tariff;    // type -> price/hr

    double totalRevenue = 0.0;

public:
    ParkingSystem() {
        // Rule 1: default starting hourly tariffs.
        tariff[VehicleType::Motorcycle] = 500.0;   // RWF / hour
        tariff[VehicleType::Car]        = 1000.0;  // RWF / hour
        tariff[VehicleType::Truck]      = 2000.0;  // RWF / hour
    }

    // ------------------------------------------------------------------ Task 1
    bool addSlot(int id, VehicleType t, const std::string& zone) {
        if (slots.count(id)) return false;            // unique slot id enforced
        slots.emplace(id, ParkingSlot(id, t, zone));
        return true;
    }

    bool removeSlot(int id) {
        auto it = slots.find(id);
        if (it == slots.end()) return false;
        if (it->second.isOccupied()) return false;    // cannot delete an occupied slot
        slots.erase(it);
        return true;
    }

    // ------------------------------------------------------------------ Task 2
    // Finds the first available slot that supports the given vehicle type.
    int findAvailableSlot(VehicleType t) const {
        int best = -1;
        for (const auto& kv : slots) {
            const ParkingSlot& s = kv.second;
            if (!s.isOccupied() && s.getSupportedType() == t) {
                if (best == -1 || s.getId() < best) best = s.getId(); // deterministic
            }
        }
        return best; // -1 if none
    }

    // Returns: 0 = success, 1 = already parked, 2 = no slot, 3 = bad slot.
    int registerEntry(const std::string& plate, VehicleType t,
                      std::time_t entry, int& assignedSlot) {
        if (active.count(plate)) return 1;             // a vehicle parks only once at a time
        int slotId = findAvailableSlot(t);
        if (slotId == -1) return 2;                    // graceful "no slot" handling
        auto it = slots.find(slotId);
        if (it == slots.end()) return 3;
        it->second.occupy();
        active.emplace(plate, makeVehicle(t, plate, slotId, entry));
        assignedSlot = slotId;
        return 0;
    }

    // ------------------------------------------------------------------ Task 3
    // Billing: partial hour -> full hour. Minimum one hour once parked.
    static long billedHoursFor(long durationMinutes) {
        if (durationMinutes <= 0) return 1;            // any stay is at least 1 hour
        return static_cast<long>(std::ceil(durationMinutes / 60.0));
    }

    double getTariff(VehicleType t) const {
        auto it = tariff.find(t);
        return it == tariff.end() ? 0.0 : it->second;
    }

    bool updateTariff(VehicleType t, double price) {
        if (price < 0) return false;
        tariff[t] = price;                              // affects future exits only
        return true;
    }

    // ------------------------------------------------------------------ Task 4
    // Returns true on success and fills `out` with the completed record.
    bool registerExit(const std::string& plate, std::time_t exitTime,
                      ParkingRecord& out) {
        auto it = active.find(plate);
        if (it == active.end()) return false;          // vehicle is not currently parked

        Vehicle* v = it->second.get();
        long durMin = static_cast<long>(std::difftime(exitTime, v->getEntryTime()) / 60.0);
        if (durMin < 0) durMin = 0;
        long hours  = billedHoursFor(durMin);
        double rate = getTariff(v->type());            // CURRENT active price at exit
        double fee  = hours * rate;

        ParkingRecord rec;
        rec.plate           = v->getPlate();
        rec.type            = v->type();
        rec.slotId          = v->getSlotId();
        rec.entryTime       = v->getEntryTime();
        rec.exitTime        = exitTime;
        rec.durationMinutes = durMin;
        rec.billedHours     = hours;
        rec.rateApplied     = rate;                    // snapshot -> immune to later updates
        rec.fee             = fee;

        // Release the slot, drop from active, archive into history.
        auto slotIt = slots.find(v->getSlotId());
        if (slotIt != slots.end()) {
            slotIt->second.release();
            rec.zone = slotIt->second.getZone();
        }
        history.push_back(rec);
        totalRevenue += fee;
        active.erase(it);
        out = rec;
        return true;
    }

    // ------------------------------------------------------------------ Reports
    const std::unordered_map<int, ParkingSlot>& getSlots()        const { return slots; }
    const std::unordered_map<std::string, std::unique_ptr<Vehicle>>& getActive() const { return active; }
    const std::vector<ParkingRecord>&            getHistory()     const { return history; }
    double getTotalRevenue() const { return totalRevenue; }

    long countAvailable() const {
        long c = 0;
        for (const auto& kv : slots) if (!kv.second.isOccupied()) ++c;
        return c;
    }
};

// =============================================================================
//  Console / input helpers
// =============================================================================
static std::string fmtTime(std::time_t t) {
    char buf[32];
    std::tm* lt = std::localtime(&t);
    if (!lt) return "-";
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", lt);
    return std::string(buf);
}

static void clearLine() {
    std::cin.clear();
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
}

static int readInt(const std::string& prompt) {
    int x;
    while (true) {
        std::cout << prompt;
        if (std::cin >> x) { clearLine(); return x; }
        std::cout << "  ! Please enter a valid whole number.\n";
        clearLine();
    }
}

static double readDouble(const std::string& prompt) {
    double x;
    while (true) {
        std::cout << prompt;
        if (std::cin >> x) { clearLine(); return x; }
        std::cout << "  ! Please enter a valid number.\n";
        clearLine();
    }
}

static std::string readLineTrimmed(const std::string& prompt) {
    std::cout << prompt;
    std::string s;
    std::getline(std::cin, s);
    // trim
    size_t a = s.find_first_not_of(" \t");
    size_t b = s.find_last_not_of(" \t");
    if (a == std::string::npos) return "";
    return s.substr(a, b - a + 1);
}

// Normalises a plate to uppercase and removes inner spaces (so "rab 123 a"
// and "RAB123A" are treated as the same vehicle).
static std::string normalizePlate(const std::string& raw) {
    std::string out;
    for (char c : raw)
        if (c != ' ' && c != '\t')
            out += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return out;
}

// A plate is valid when it is 4-10 characters long, made only of letters and
// digits, and contains at least one letter and one digit. Returns false with a
// reason in `why` otherwise.
static bool isValidPlate(const std::string& p, std::string& why) {
    if (p.size() < 4 || p.size() > 10) {
        why = "a plate must be 4 to 10 characters long";
        return false;
    }
    bool hasLetter = false, hasDigit = false;
    for (char c : p) {
        if (std::isalpha(static_cast<unsigned char>(c)))      hasLetter = true;
        else if (std::isdigit(static_cast<unsigned char>(c))) hasDigit = true;
        else { why = "a plate may only contain letters and digits"; return false; }
    }
    if (!hasLetter || !hasDigit) {
        why = "a plate must contain both letters and digits";
        return false;
    }
    return true;
}

// Prompts until a valid plate is entered, or returns false if the user cancels
// by entering nothing (empty line).
static bool readPlate(const std::string& prompt, std::string& out) {
    while (true) {
        std::string raw = readLineTrimmed(prompt);
        if (raw.empty()) return false;                  // empty = cancel
        std::string plate = normalizePlate(raw);
        std::string why;
        if (isValidPlate(plate, why)) { out = plate; return true; }
        std::cout << "  That plate doesn't look right - " << why << ".\n"
                  << "  Example: RAB123A. (Press Enter on an empty line to cancel.)\n";
    }
}

// Reads a vehicle type 1/2/3, returns false if user cancels with 0.
static bool readVehicleType(VehicleType& out) {
    while (true) {
        int c = readInt("  Vehicle type (1=Motorcycle, 2=Car, 3=Truck, 0=cancel): ");
        switch (c) {
            case 1: out = VehicleType::Motorcycle; return true;
            case 2: out = VehicleType::Car;        return true;
            case 3: out = VehicleType::Truck;      return true;
            case 0: return false;
            default: std::cout << "  ! Choose 1, 2, 3 or 0.\n";
        }
    }
}

// =============================================================================
//  Menu actions
// =============================================================================
static void doConfigureSlot(ParkingSystem& sys) {
    std::cout << "\n  Add a parking space\n";
    int id = readInt("  Space number: ");
    if (id <= 0) { std::cout << "  Sorry, the space number must be a positive number.\n"; return; }
    VehicleType t;
    if (!readVehicleType(t)) { std::cout << "  No problem, cancelled.\n"; return; }
    std::string zone = readLineTrimmed("  Zone / area (e.g. ZoneA): ");
    if (zone.empty()) { std::cout << "  Please enter a zone.\n"; return; }

    if (sys.addSlot(id, t, zone))
        std::cout << "  Done! Space " << id << " for " << typeToString(t)
                  << "s in zone " << zone << " is now open.\n";
    else
        std::cout << "  Space number " << id << " is already in use. Try another number.\n";
}

static void doRemoveSlot(ParkingSystem& sys) {
    std::cout << "\n  Remove a parking space\n";
    int id = readInt("  Space number to remove: ");
    if (sys.removeSlot(id))
        std::cout << "  Done! Space " << id << " has been removed.\n";
    else
        std::cout << "  Couldn't remove it - the space doesn't exist or a vehicle is parked there.\n";
}

static void doListSlots(const ParkingSystem& sys) {
    std::cout << "\n  All parking spaces\n";
    const auto& slots = sys.getSlots();
    if (slots.empty()) { std::cout << "  No parking spaces yet. Add one from the menu (option 1).\n"; return; }

    // Sort by id for a stable, readable view.
    std::vector<const ParkingSlot*> v;
    for (const auto& kv : slots) v.push_back(&kv.second);
    std::sort(v.begin(), v.end(),
              [](const ParkingSlot* a, const ParkingSlot* b){ return a->getId() < b->getId(); });

    std::cout << std::left
              << std::setw(8)  << "Space"
              << std::setw(14) << "For"
              << std::setw(14) << "Zone"
              << std::setw(12) << "Status" << "\n";
    std::cout << std::string(48, '-') << "\n";
    for (auto* s : v)
        std::cout << std::left
                  << std::setw(8)  << s->getId()
                  << std::setw(14) << typeToString(s->getSupportedType())
                  << std::setw(14) << s->getZone()
                  << std::setw(12) << s->statusText() << "\n";
}

static void doAvailableSlots(const ParkingSystem& sys) {
    std::cout << "\n  Available parking spaces\n";
    std::vector<const ParkingSlot*> v;
    for (const auto& kv : sys.getSlots())
        if (!kv.second.isOccupied()) v.push_back(&kv.second);
    std::sort(v.begin(), v.end(),
              [](const ParkingSlot* a, const ParkingSlot* b){ return a->getId() < b->getId(); });

    if (v.empty()) { std::cout << "  Sorry, every space is full right now.\n"; return; }
    for (auto* s : v)
        std::cout << "  Space " << s->getId() << " - for " << typeToString(s->getSupportedType())
                  << "s - zone " << s->getZone() << "\n";
    std::cout << "  " << v.size() << " space(s) free.\n";
}

static void doVehicleEntry(ParkingSystem& sys) {
    std::cout << "\n  Park a vehicle\n";
    std::string plate;
    if (!readPlate("  Vehicle plate number (e.g. RAB123A): ", plate)) {
        std::cout << "  No problem, cancelled.\n"; return;
    }
    VehicleType t;
    if (!readVehicleType(t)) { std::cout << "  No problem, cancelled.\n"; return; }
    std::time_t entry = std::time(nullptr);   // entry time is recorded automatically

    int slot = -1;
    int rc = sys.registerEntry(plate, t, entry, slot);
    switch (rc) {
        case 0:
            std::cout << "  Welcome! " << plate << " (" << typeToString(t)
                      << ") is parked in space " << slot << ".\n"
                      << "  Time in: " << fmtTime(entry) << "\n";
            break;
        case 1: std::cout << "  " << plate << " is already parked here.\n"; break;
        case 2: std::cout << "  Sorry, there is no free space for a " << typeToString(t)
                          << " right now.\n"; break;
        default: std::cout << "  Something went wrong. Please try again.\n";
    }
}

static void doVehicleExit(ParkingSystem& sys) {
    std::cout << "\n  Check out a vehicle\n";
    std::string plate;
    if (!readPlate("  Vehicle plate number (e.g. RAB123A): ", plate)) {
        std::cout << "  No problem, cancelled.\n"; return;
    }

    auto it = sys.getActive().find(plate);
    if (it == sys.getActive().end()) {
        std::cout << "  We couldn't find a parked vehicle with plate " << plate << ".\n";
        return;
    }
    std::time_t entry = it->second->getEntryTime();
    // Checkout time is normally "now". Enter a number of minutes only if you
    // want to record a specific length of stay (handy for testing the fee).
    int stay = readInt("  Minutes parked (0 = use the real clock): ");
    std::time_t exitTime = (stay <= 0) ? std::time(nullptr)
                                       : entry + static_cast<std::time_t>(stay) * 60;

    ParkingRecord rec;
    if (sys.registerExit(plate, exitTime, rec)) {
        std::cout << "\n  +--------------- PARKING RECEIPT ---------------+\n";
        std::cout << "    Vehicle    : " << rec.plate << " (" << typeToString(rec.type) << ")\n";
        std::cout << "    Space      : " << rec.slotId << "  (zone " << rec.zone << ")\n";
        std::cout << "    Time in    : " << fmtTime(rec.entryTime) << "\n";
        std::cout << "    Time out   : " << fmtTime(rec.exitTime) << "\n";
        std::cout << "    Stayed     : " << rec.durationMinutes << " min  (charged "
                  << rec.billedHours << " hour(s))\n";
        std::cout << "    Price/hour : " << std::fixed << std::setprecision(0)
                  << rec.rateApplied << " RWF\n";
        std::cout << "    TOTAL TO PAY: " << std::fixed << std::setprecision(0)
                  << rec.fee << " RWF\n";
        std::cout << "  +-----------------------------------------------+\n";
        std::cout << "  Thank you, drive safely!\n";
    } else {
        std::cout << "  Sorry, checkout could not be completed.\n";
    }
}

static void doUpdatePrice(ParkingSystem& sys) {
    std::cout << "\n  Change parking prices\n";
    std::cout << "  Prices now (RWF per hour):\n";
    std::cout << "    Motorcycle: " << sys.getTariff(VehicleType::Motorcycle) << "\n";
    std::cout << "    Car       : " << sys.getTariff(VehicleType::Car) << "\n";
    std::cout << "    Truck     : " << sys.getTariff(VehicleType::Truck) << "\n";
    VehicleType t;
    if (!readVehicleType(t)) { std::cout << "  No problem, cancelled.\n"; return; }
    double price = readDouble("  New price per hour (RWF): ");
    if (sys.updateTariff(t, price))
        std::cout << "  Done! " << typeToString(t) << " is now charged " << std::fixed
                  << std::setprecision(0) << price
                  << " RWF/hour. Past receipts stay the same.\n";
    else
        std::cout << "  The price cannot be negative. Please try again.\n";
}

static void doParkedVehicles(const ParkingSystem& sys) {
    std::cout << "\n  Vehicles currently parked\n";
    const auto& act = sys.getActive();
    if (act.empty()) { std::cout << "  No vehicles are parked right now.\n"; return; }

    std::vector<const Vehicle*> v;
    for (const auto& kv : act) v.push_back(kv.second.get());
    std::sort(v.begin(), v.end(),
              [](const Vehicle* a, const Vehicle* b){ return a->getSlotId() < b->getSlotId(); });

    std::cout << std::left
              << std::setw(14) << "Plate"
              << std::setw(14) << "Type"
              << std::setw(8)  << "Space"
              << std::setw(18) << "Time in" << "\n";
    std::cout << std::string(54, '-') << "\n";
    for (auto* p : v)
        std::cout << std::left
                  << std::setw(14) << p->getPlate()
                  << std::setw(14) << p->typeName()
                  << std::setw(8)  << p->getSlotId()
                  << std::setw(18) << fmtTime(p->getEntryTime()) << "\n";
}

static void doHistory(const ParkingSystem& sys) {
    std::cout << "\n  Parking history\n";
    const auto& h = sys.getHistory();
    if (h.empty()) { std::cout << "  No vehicles have checked out yet.\n"; return; }

    std::cout << std::left
              << std::setw(12) << "Plate"
              << std::setw(12) << "Type"
              << std::setw(6)  << "Space"
              << std::setw(8)  << "Hours"
              << std::setw(10) << "Price/hr"
              << std::setw(10) << "Paid" << "\n";
    std::cout << std::string(58, '-') << "\n";
    for (const auto& r : h)
        std::cout << std::left
                  << std::setw(12) << r.plate
                  << std::setw(12) << typeToString(r.type)
                  << std::setw(6)  << r.slotId
                  << std::setw(8)  << r.billedHours
                  << std::setw(10) << std::fixed << std::setprecision(0) << r.rateApplied
                  << std::setw(10) << std::fixed << std::setprecision(0) << r.fee << "\n";
}

static void doDailyRevenue(const ParkingSystem& sys) {
    std::cout << "\n  Today's earnings\n";
    const auto& h = sys.getHistory();
    long countByType[3] = {0,0,0};
    double feeByType[3] = {0,0,0};
    for (const auto& r : h) {
        int i = static_cast<int>(r.type);
        countByType[i]++;
        feeByType[i] += r.fee;
    }
    std::cout << "  Vehicles served: " << h.size() << "\n";
    std::cout << "    Motorcycles: " << countByType[0] << "  ->  "
              << std::fixed << std::setprecision(0) << feeByType[0] << " RWF\n";
    std::cout << "    Cars       : " << countByType[1] << "  ->  "
              << std::fixed << std::setprecision(0) << feeByType[1] << " RWF\n";
    std::cout << "    Trucks     : " << countByType[2] << "  ->  "
              << std::fixed << std::setprecision(0) << feeByType[2] << " RWF\n";
    std::cout << "  -----------------------------------\n";
    std::cout << "  TOTAL EARNED: " << std::fixed << std::setprecision(0)
              << sys.getTotalRevenue() << " RWF\n";
}

// =============================================================================
//  Menu
// =============================================================================
static void printMenu() {
    std::cout << "\n";
    std::cout << "  +==================================================+\n";
    std::cout << "  |          SMART PARKING  -  Kigali City           |\n";
    std::cout << "  +==================================================+\n";
    std::cout << "\n";
    std::cout << "   Parking spaces\n";
    std::cout << "      1.  Add a parking space\n";
    std::cout << "      2.  Remove a parking space\n";
    std::cout << "      3.  View all parking spaces\n";
    std::cout << "\n";
    std::cout << "   Vehicles\n";
    std::cout << "      4.  Park a vehicle\n";
    std::cout << "      5.  Check out a vehicle  (calculate fee)\n";
    std::cout << "\n";
    std::cout << "   Pricing & reports\n";
    std::cout << "      6.  Change parking prices\n";
    std::cout << "      7.  Available spaces\n";
    std::cout << "      8.  Vehicles currently parked\n";
    std::cout << "      9.  Parking history\n";
    std::cout << "     10.  Today's earnings\n";
    std::cout << "\n";
    std::cout << "      0.  Exit\n";
    std::cout << "  ----------------------------------------------------\n";
}

int main() {
    ParkingSystem sys;
    std::cout << "Welcome to the Smart Parking Management System (Kigali City)\n";

    while (true) {
        printMenu();
        int choice = readInt("  Select option: ");
        switch (choice) {
            case 1:  doConfigureSlot(sys);   break;
            case 2:  doRemoveSlot(sys);      break;
            case 3:  doListSlots(sys);       break;
            case 4:  doVehicleEntry(sys);    break;
            case 5:  doVehicleExit(sys);     break;
            case 6:  doUpdatePrice(sys);     break;
            case 7:  doAvailableSlots(sys);  break;
            case 8:  doParkedVehicles(sys);  break;
            case 9:  doHistory(sys);         break;
            case 10: doDailyRevenue(sys);    break;
            case 0:
                std::cout << "\n  Thank you for using Smart Parking. Goodbye!\n";
                return 0;
            default:
                std::cout << "  Please choose a number between 0 and 10.\n";
        }
    }
}
