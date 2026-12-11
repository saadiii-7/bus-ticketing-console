#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <cctype>

using namespace std;

// constants for array sizes, fares, and discounts
const int NUM_COMPANIES  = 5;
const int NUM_CITIES     = 6;
const int SEAT_ROWS      = 10;
const int SEAT_COLS      = 4;
const int TOTAL_SEATS    = 38;   // 40 spots minus 2 for the bus door
const int MAX_SCHEDULES  = 2000; // 30 routes x 31 days x 2 timings = 1860
const int MAX_BOOKINGS   = 500;
const int MAX_PASSENGERS = 10;
const int MAX_STOPS      = 8;

const double MEAL_PRICE         = 500.0; // PKR per passenger per leg
const double SPECIAL_DISCOUNT   = 0.20;  // 20% off for special passengers
const double ROUNDTRIP_DISCOUNT = 0.05;  // 5% off for round-trip bookings
const double TAX_RATE           = 0.05;  // 5% service tax

const string BUS_COMPANIES[NUM_COMPANIES] = {
    "Daewoo Express",
    "Faisal Movers",
    "Skyways",
    "Kohistan Express",
    "Road Master"
};

const string CITIES[NUM_CITIES] = {
    "Islamabad",
    "Lahore",
    "Multan",
    "Faisalabad",
    "Peshawar",
    "Karachi"
};

// master file that keeps record of all tickets booked and cancelled
const string ALL_BOOKINGS_FILE = "all_bookings.txt";

// enums for trip type, gender, and payment options
enum TripType {
    ONE_WAY = 1,
    ROUND_TRIP = 2
};

enum Gender {
    MALE = 1,
    FEMALE = 2,
    OTHER = 3
};

enum PaymentMethod {
    CASH = 1,
    CARD = 2,
    JAZZCASH = 3,
    EASYPAISA = 4
};

// structs to organize dates, stops, passengers, buses, and bookings
struct Date {
    int day;
    int month;
    int year;
};

struct BusStop {
    string terminalName;
    string time;
};

struct Passenger {
    string name;
    int age;
    string cnic;
    Gender gender;
    bool isSpecial;
    bool wantsMeal;
    int seatNumber;
    int returnSeatNumber; // 0 for one-way trips
};

struct BusSchedule {
    int scheduleId;
    string busName;
    string fromCity;
    string toCity;
    Date travelDate;
    string departureTime;
    string arrivalTime;
    double baseFare;
    int availableSeats;
    char seatMap[SEAT_ROWS][SEAT_COLS]; // 'O' = Open, 'X' = Booked, 'D' = Bus Door
};

struct BookingRecord {
    int ticketId;
    int scheduleId;
    int returnScheduleId; // -1 for one-way trips
    int seatCount;
    int seatNumbers[MAX_PASSENGERS];
    int returnSeatCount;
    int returnSeatNumbers[MAX_PASSENGERS];
};

struct CompanyRoute {
    string companyName;
    string routeTitle;
    int stopCount;
    BusStop stops[6];
};

// simple custom random number generator (since cstdlib/ctime are not used)
unsigned long randomSeed = 2463534242UL;

void updateRandomSeed(const string& text) {
    for (size_t i = 0; i < text.length(); i++) {
        randomSeed = randomSeed * 131UL + static_cast<unsigned long>(text[i]) + 17UL;
    }
}

int getRandomNumber(int minVal, int maxVal) {
    randomSeed = (1103515245UL * randomSeed + 12345UL) & 0x7FFFFFFFUL;
    unsigned long range = static_cast<unsigned long>(maxVal - minVal + 1);
    return minVal + static_cast<int>(randomSeed % range);
}

long getAbsoluteValue(long value) {
    return (value < 0) ? -value : value;
}

// converts any string to uppercase
string toUpperCase(string text) {
    for (size_t i = 0; i < text.length(); i++) {
        text[i] = static_cast<char>(toupper(static_cast<unsigned char>(text[i])));
    }
    return text;
}

// formats decimal money to 2 decimal places without iomanip
string formatMoney(double amount) {
    bool isNegative = (amount < 0.0);
    if (isNegative) amount = -amount;

    long long totalCents = static_cast<long long>(amount * 100.0 + 0.5);
    long long rupees = totalCents / 100;
    int paisa = static_cast<int>(totalCents % 100);

    ostringstream output;
    if (isNegative) output << "-";
    output << rupees << "." << (paisa < 10 ? "0" : "") << paisa;
    return output.str();
}

// removes spaces from start and end of user input
string trimText(const string& text) {
    size_t start = 0;
    while (start < text.length() && isspace(static_cast<unsigned char>(text[start]))) {
        start++;
    }
    size_t end = text.length();
    while (end > start && isspace(static_cast<unsigned char>(text[end - 1]))) {
        end--;
    }
    return text.substr(start, end - start);
}

// converts string to integer safely
bool stringToInt(const string& text, int& result) {
    string cleaned = trimText(text);
    if (cleaned.empty()) return false;

    size_t startIdx = (cleaned[0] == '-') ? 1 : 0;
    if (startIdx == cleaned.length()) return false;

    for (size_t i = startIdx; i < cleaned.length(); i++) {
        if (!isdigit(static_cast<unsigned char>(cleaned[i]))) return false;
    }

    istringstream stream(cleaned);
    long long tempValue = 0;
    stream >> tempValue;
    if (stream.fail() || !stream.eof()) return false;
    if (tempValue < -2147483647LL || tempValue > 2147483647LL) return false;

    result = static_cast<int>(tempValue);
    return true;
}

// reads the integer written after ':' in a saved booking line
bool getIntAfterColon(const string& line, int& outValue) {
    size_t colonPos = line.find(':');
    if (colonPos == string::npos) return false;
    return stringToInt(line.substr(colonPos + 1), outValue);
}

// overloaded header functions for screen titles
void displayHeader(const string& title) {
    cout << "\n====================================================================\n";
    cout << "\t\t" << title << "\n";
    cout << "====================================================================\n";
}

void displayHeader(const string& title, const string& subtitle) {
    cout << "\n====================================================================\n";
    cout << "\t\t" << title << "\n";
    cout << "\t" << subtitle << "\n";
    cout << "====================================================================\n";
}

void pauseScreen() {
    cout << "\nPress ENTER to continue...";
    string dummy;
    getline(cin, dummy);
}

// takes a valid integer within a given range
int getValidInt(const string& prompt, int minVal, int maxVal) {
    while (true) {
        cout << prompt;
        string input;
        getline(cin, input);
        input = trimText(input);

        if (input.empty()) {
            cout << "  [Error] Input cannot be empty. Please try again.\n";
            continue;
        }

        int value = 0;
        if (!stringToInt(input, value)) {
            cout << "  [Error] Please enter a valid whole number.\n";
            continue;
        }

        if (value < minVal || value > maxVal) {
            cout << "  [Error] Value must be between " << minVal << " and " << maxVal << ".\n";
            continue;
        }
        return value;
    }
}

// takes any non-negative whole number (used for passenger age)
int getNonNegativeInt(const string& prompt) {
    while (true) {
        cout << prompt;
        string input;
        getline(cin, input);
        input = trimText(input);

        if (input.empty()) {
            cout << "  [Error] Input cannot be empty. Please try again.\n";
            continue;
        }

        int value = 0;
        if (!stringToInt(input, value)) {
            cout << "  [Error] Please enter a valid whole number.\n";
            continue;
        }

        if (value < 0) {
            cout << "  [Error] Value cannot be negative. Please try again.\n";
            continue;
        }
        return value;
    }
}

string getNonEmptyInput(const string& prompt) {
    while (true) {
        cout << prompt;
        string input;
        getline(cin, input);
        input = trimText(input);

        if (input.empty()) {
            cout << "  [Error] This field cannot be empty.\n";
            continue;
        }
        return input;
    }
}

char getYesNo(const string& prompt) {
    while (true) {
        cout << prompt;
        string input;
        getline(cin, input);
        input = trimText(input);

        if (input.length() == 1) {
            char choice = static_cast<char>(toupper(static_cast<unsigned char>(input[0])));
            if (choice == 'Y' || choice == 'N') return choice;
        }
        cout << "  [Error] Please enter 'Y' for Yes or 'N' for No.\n";
    }
}

// checks for 13-digit CNIC and formats it as XXXXX-XXXXXXX-X
string getValidCNIC(const string& prompt) {
    while (true) {
        cout << prompt;
        string rawInput;
        getline(cin, rawInput);
        rawInput = trimText(rawInput);

        string digits = "";
        bool hasBadChar = false;
        for (size_t i = 0; i < rawInput.length(); i++) {
            if (isdigit(static_cast<unsigned char>(rawInput[i]))) {
                digits += rawInput[i];
            } else if (rawInput[i] != '-') {
                hasBadChar = true;
                break;
            }
        }

        if (hasBadChar || digits.length() != 13) {
            cout << "  [Error] CNIC must have exactly 13 digits (e.g. 35202-1234567-1).\n";
            continue;
        }
        return digits.substr(0, 5) + "-" + digits.substr(5, 7) + "-" + digits.substr(12, 1);
    }
}

// converts date into total days to compare or find nearest available dates
long dateToDays(const Date& date) {
    int a = (14 - date.month) / 12;
    int y = date.year + 4800 - a;
    int m = date.month + 12 * a - 3;
    return date.day + (153 * m + 2) / 5 + 365L * y + y / 4 - y / 100 + y / 400 - 32045;
}

string formatDate(const Date& date) {
    string dayStr   = (date.day < 10 ? "0" : "") + to_string(date.day);
    string monthStr = (date.month < 10 ? "0" : "") + to_string(date.month);
    return dayStr + "-" + monthStr + "-" + to_string(date.year);
}

string genderToString(Gender gender) {
    switch (gender) {
        case MALE:   return "Male";
        case FEMALE: return "Female";
        default:     return "Other";
    }
}

string paymentMethodToString(PaymentMethod method) {
    switch (method) {
        case CASH:      return "Cash at Terminal";
        case CARD:      return "Credit / Debit Card";
        case JAZZCASH:  return "JazzCash";
        case EASYPAISA: return "EasyPaisa";
        default:        return "Unknown";
    }
}

// sets up the 10x4 2D seat map with BUS DOOR on Row 4 left side
void setupSeatMap(char seatMap[SEAT_ROWS][SEAT_COLS]) {
    for (int row = 0; row < SEAT_ROWS; row++) {
        for (int col = 0; col < SEAT_COLS; col++) {
            if (row == 3 && (col == 0 || col == 1)) {
                seatMap[row][col] = 'D'; // bus door spot
            } else {
                seatMap[row][col] = 'O'; // available seat
            }
        }
    }
}

// returns seat number (1-38) at a specific row and column
int getSeatNumberAt(int targetRow, int targetCol) {
    if (targetRow == 3 && (targetCol == 0 || targetCol == 1)) return -1;

    int seatNum = 0;
    for (int row = 0; row < SEAT_ROWS; row++) {
        for (int col = 0; col < SEAT_COLS; col++) {
            if (row == 3 && (col == 0 || col == 1)) continue;
            seatNum++;
            if (row == targetRow && col == targetCol) return seatNum;
        }
    }
    return -1;
}

// converts a seat number (1-38) back to its row and column in the 2D array
bool seatNumberToRowCol(int seatNum, int& outRow, int& outCol) {
    if (seatNum < 1 || seatNum > TOTAL_SEATS) return false;

    int count = 0;
    for (int row = 0; row < SEAT_ROWS; row++) {
        for (int col = 0; col < SEAT_COLS; col++) {
            if (row == 3 && (col == 0 || col == 1)) continue;
            count++;
            if (count == seatNum) {
                outRow = row;
                outCol = col;
                return true;
            }
        }
    }
    return false;
}

// prints the bus seating map with FRONT on left, DRIVER on right, BUS DOOR on row 4 left
void displaySeatMap(const char seatMap[SEAT_ROWS][SEAT_COLS]) {
    cout << "\n\t================ BUS SEATING LAYOUT (38 SEATS) ================\n";
    cout << "\t\t[FRONT]\t\t\t\t\t[DRIVER]\n";
    cout << "\t---------------------------------------------------------------\n";
    cout << "\t\tLEFT (2)\t   AISLE\tRIGHT (2)\n";
    cout << "\t---------------------------------------------------------------\n";

    for (int row = 0; row < SEAT_ROWS; row++) {
        cout << "\tRow " << (row + 1 < 10 ? "0" : "") << (row + 1) << ":  ";

        // left side (columns 0 and 1)
        if (row == 3) {
            cout << "[  BUS DOOR  ] ";
        } else {
            for (int col = 0; col < 2; col++) {
                int seatNum = getSeatNumberAt(row, col);
                if (seatMap[row][col] == 'X') {
                    cout << "[ XX ]";
                } else {
                    cout << "[ " << (seatNum < 10 ? "0" : "") << seatNum << " ]";
                }
                cout << (col == 0 ? "  " : " ");
            }
        }

        // center walking aisle
        cout << " |  |  ";

        // right side (columns 2 and 3)
        for (int col = 2; col < 4; col++) {
            int seatNum = getSeatNumberAt(row, col);
            if (seatMap[row][col] == 'X') {
                cout << "[ XX ]";
            } else {
                cout << "[ " << (seatNum < 10 ? "0" : "") << seatNum << " ]";
            }
            cout << (col == 2 ? "  " : "");
        }
        cout << "\n";
    }

    cout << "\n\tLegend: [ 01 ] = Available\t[ XX ] = Booked\n\n";
}

// helper to let a passenger pick one available seat from a temporary seat map
int pickSeatFromMap(char tempSeatMap[SEAT_ROWS][SEAT_COLS], const BusSchedule& bus,
                    const string& legLabel, const string& passengerName) {
    cout << "\n  [" << legLabel << "] " << bus.busName << " | "
         << bus.fromCity << " -> " << bus.toCity << " | "
         << formatDate(bus.travelDate) << " (" << bus.departureTime << ")\n";
    displaySeatMap(tempSeatMap);

    while (true) {
        int seatChoice = getValidInt("  Select " + legLabel + " Seat (1-38) for "
                                     + passengerName + ": ", 1, TOTAL_SEATS);
        int row = 0, col = 0;
        if (!seatNumberToRowCol(seatChoice, row, col)) {
            cout << "  [Error] Invalid seat number.\n";
            continue;
        }
        if (tempSeatMap[row][col] == 'X') {
            cout << "  [Error] Seat " << seatChoice << " is already booked. Pick another seat.\n";
        } else if (tempSeatMap[row][col] == 'D') {
            cout << "  [Error] That spot is the bus door.\n";
        } else {
            tempSeatMap[row][col] = 'X';
            cout << "  [OK] " << legLabel << " Seat #" << seatChoice
                 << " reserved for " << passengerName << ".\n";
            return seatChoice;
        }
    }
}

// bubble sort to arrange ticket IDs in ascending order before binary search
void bubbleSortTicketIDs(int ticketIds[], int count) {
    for (int i = 0; i < count - 1; i++) {
        bool swapped = false;
        for (int j = 0; j < count - 1 - i; j++) {
            if (ticketIds[j] > ticketIds[j + 1]) {
                int temp = ticketIds[j];
                ticketIds[j] = ticketIds[j + 1];
                ticketIds[j + 1] = temp;
                swapped = true;
            }
        }
        if (!swapped) break;
    }
}

// binary search to find a ticket ID in the sorted array
int binarySearchTicketID(const int sortedIds[], int count, int targetId) {
    int low = 0;
    int high = count - 1;
    while (low <= high) {
        int mid = low + (high - low) / 2;
        if (sortedIds[mid] == targetId) {
            return mid;
        } else if (sortedIds[mid] < targetId) {
            low = mid + 1;
        } else {
            high = mid - 1;
        }
    }
    return -1;
}

// insertion sort to sort matching buses by closest date first, then lower fare
void insertionSortSchedules(int matchIndices[], int count,
                            const BusSchedule schedules[],
                            const Date& wantedDate) {
    long wantedDays = dateToDays(wantedDate);

    for (int i = 1; i < count; i++) {
        int keyIndex = matchIndices[i];
        long keyDiff = getAbsoluteValue(dateToDays(schedules[keyIndex].travelDate) - wantedDays);
        double keyFare = schedules[keyIndex].baseFare;

        int j = i - 1;
        while (j >= 0) {
            long currentDiff = getAbsoluteValue(dateToDays(schedules[matchIndices[j]].travelDate) - wantedDays);
            double currentFare = schedules[matchIndices[j]].baseFare;

            if (currentDiff > keyDiff || (currentDiff == keyDiff && currentFare > keyFare)) {
                matchIndices[j + 1] = matchIndices[j];
                j--;
            } else {
                break;
            }
        }
        matchIndices[j + 1] = keyIndex;
    }
}

// linear search to locate a bus schedule by its ID
int findScheduleById(const BusSchedule schedules[], int scheduleCount, int scheduleId) {
    for (int i = 0; i < scheduleCount; i++) {
        if (schedules[i].scheduleId == scheduleId) {
            return i;
        }
    }
    return -1;
}

// searches and displays available buses (exact or nearest date) and returns chosen schedule index
int selectBusSchedule(const BusSchedule schedules[], int scheduleCount,
                      const string& fromCity, const string& toCity,
                      const Date& wantedDate, int passengerCount,
                      const string& legLabel) {
    int exactMatches[MAX_SCHEDULES];
    int exactCount = 0;
    int routeMatches[MAX_SCHEDULES];
    int routeCount = 0;
    long wantedDays = dateToDays(wantedDate);

    for (int i = 0; i < scheduleCount; i++) {
        if (schedules[i].fromCity == fromCity && schedules[i].toCity == toCity) {
            routeMatches[routeCount++] = i;
            if (dateToDays(schedules[i].travelDate) == wantedDays &&
                schedules[i].availableSeats >= passengerCount) {
                exactMatches[exactCount++] = i;
            }
        }
    }

    int matchingBuses[MAX_SCHEDULES];
    int matchCount = 0;

    if (exactCount > 0) {
        for (int i = 0; i < exactCount; i++) {
            matchingBuses[matchCount++] = exactMatches[i];
        }
        insertionSortSchedules(matchingBuses, matchCount, schedules, wantedDate);
        cout << "\n>>> Available " << legLabel << " Buses (" << fromCity << " -> " << toCity
             << ") on (" << formatDate(wantedDate) << "):\n";
    } else {
        for (int i = 0; i < routeCount; i++) {
            if (schedules[routeMatches[i]].availableSeats >= passengerCount) {
                matchingBuses[matchCount++] = routeMatches[i];
            }
        }
        if (matchCount == 0) {
            cout << "\n  [Notice] No " << legLabel << " buses have " << passengerCount
                 << " open seats on " << fromCity << " -> " << toCity << ".\n";
            return -1;
        }
        insertionSortSchedules(matchingBuses, matchCount, schedules, wantedDate);
        cout << "\n>>> No exact-date " << legLabel << " bus available for " << formatDate(wantedDate)
             << ". Showing NEAREST available dates (" << fromCity << " -> " << toCity << "):\n";
    }

    cout << "----------------------------------------------------------------------------\n";
    cout << "No.\tBus Operator\t\tDate\t\tDepart\t\tSeats\tFare(PKR)\n";
    cout << "----------------------------------------------------------------------------\n";

    int maxDisplay = (matchCount > 6) ? 6 : matchCount;
    for (int i = 0; i < maxDisplay; i++) {
        const BusSchedule& bus = schedules[matchingBuses[i]];
        string nameTabs = (bus.busName.length() < 8) ? "\t\t\t" : ((bus.busName.length() < 16) ? "\t\t" : "\t");
        cout << (i + 1) << "\t"
             << bus.busName << nameTabs
             << formatDate(bus.travelDate) << "\t"
             << bus.departureTime << "\t"
             << bus.availableSeats << "/38\t"
             << static_cast<long long>(bus.baseFare + 0.5) << "\n";
    }
    cout << "----------------------------------------------------------------------------\n";

    int busChoice = getValidInt("Select " + legLabel + " Bus (1-" + to_string(maxDisplay)
                                + ", or 0 to cancel): ", 0, maxDisplay);
    if (busChoice == 0) return -1;

    return matchingBuses[busChoice - 1];
}

// fills intermediate highway stops for a given route
int getStopsForRoute(const string& fromCity, const string& toCity,
                     const string& depTime, const string& arrTime,
                     BusStop stops[]) {
    int count = 0;
    stops[count++] = { fromCity + " Main Bus Terminal (Departure)", depTime };

    if ((fromCity == "Islamabad" && toCity == "Lahore") ||
        (fromCity == "Lahore" && toCity == "Islamabad")) {
        stops[count++] = { "Chakri / M-2 Toll Plaza", "+01h 00m" };
        stops[count++] = { "Kallar Kahar Rest Area (15 min stop)", "+02h 00m" };
        stops[count++] = { "Bhera Service Area", "+02h 45m" };
    } else if ((fromCity == "Islamabad" && toCity == "Peshawar") ||
               (fromCity == "Peshawar" && toCity == "Islamabad")) {
        stops[count++] = { "Burhan Interchange (M-1)", "+00h 45m" };
        stops[count++] = { "Swabi Rest Area", "+01h 30m" };
        stops[count++] = { "Rashakai Interchange", "+02h 00m" };
    } else if ((fromCity == "Lahore" && toCity == "Multan") ||
               (fromCity == "Multan" && toCity == "Lahore")) {
        stops[count++] = { "Nankana / M-3 Interchange", "+01h 15m" };
        stops[count++] = { "Rajana Service Area (15 min stop)", "+02h 30m" };
        stops[count++] = { "Khanewal Interchange", "+03h 30m" };
    } else if (fromCity == "Karachi" || toCity == "Karachi") {
        stops[count++] = { "Hyderabad Bypass / M-9", "+02h 30m" };
        stops[count++] = { "Sukkur Motorway Service Area (20 min)", "+07h 00m" };
        stops[count++] = { "Bahawalpur / Multan Hub", "+12h 00m" };
    } else if (fromCity == "Faisalabad" || toCity == "Faisalabad") {
        stops[count++] = { "Pindi Bhattian Interchange", "+01h 00m" };
        stops[count++] = { "M-4 Rest Area (15 min stop)", "+02h 00m" };
    } else {
        stops[count++] = { "Motorway Entry Interchange", "+01h 00m" };
        stops[count++] = { "Midway Highway Service Area (15 min)", "+02h 30m" };
    }

    stops[count++] = { toCity + " Main Bus Terminal (Arrival)", arrTime };
    return count;
}

void displayStopsForBus(const BusSchedule& bus, const string& legLabel) {
    cout << "\n  " << legLabel << " Route Stops for " << bus.busName << " ("
         << bus.fromCity << " -> " << bus.toCity << "):\n";

    BusStop stops[MAX_STOPS];
    int stopCount = getStopsForRoute(bus.fromCity, bus.toCity,
                                     bus.departureTime, bus.arrivalTime, stops);

    for (int i = 0; i < stopCount; i++) {
        cout << "    " << (i + 1) << ". " << stops[i].terminalName
             << "\n\t\tTime: " << stops[i].time << "\n";
    }
}

// overloaded fare calculation: single passenger fare on one leg
double calculateFare(double baseFare, bool isSpecial, bool wantsMeal) {
    double fare = baseFare;
    if (isSpecial) fare -= (baseFare * SPECIAL_DISCOUNT);
    if (wantsMeal) fare += MEAL_PRICE;
    return fare;
}

// overloaded fare calculation: full booking breakdown (supports separate departure & return fares)
double calculateFare(double depFare, double retFare, int passengerCount, TripType tripType,
                     const Passenger* passengers, double& subtotal,
                     double& specialDiscount, double& roundTripDiscount,
                     double& mealCharges, double& taxAmount) {
    int legs = (tripType == ROUND_TRIP) ? 2 : 1;
    double perPersonFare = depFare + (tripType == ROUND_TRIP ? retFare : 0.0);

    subtotal = perPersonFare * passengerCount;
    specialDiscount = 0.0;
    mealCharges = 0.0;

    for (int i = 0; i < passengerCount; i++) {
        if (passengers[i].isSpecial) {
            specialDiscount += perPersonFare * SPECIAL_DISCOUNT;
        }
        if (passengers[i].wantsMeal) {
            mealCharges += MEAL_PRICE * legs;
        }
    }

    double afterSpecial = subtotal - specialDiscount;
    roundTripDiscount = (tripType == ROUND_TRIP) ? (afterSpecial * ROUNDTRIP_DISCOUNT) : 0.0;

    double taxableAmount = afterSpecial - roundTripDiscount + mealCharges;
    taxAmount = taxableAmount * TAX_RATE;
    return taxableAmount + taxAmount;
}

// creates all in-memory bus schedules for the entire month of December 2026 (1 Dec - 31 Dec)
void initializeSchedules(BusSchedule schedules[], int& scheduleCount) {
    scheduleCount = 0;
    int nextId = 1001;

    string depTimes[3] = { "08:00 AM", "02:00 PM", "09:30 PM" };
    string arrTimes[3] = { "12:30 PM", "06:30 PM", "02:00 AM" };

    for (int fromIndex = 0; fromIndex < NUM_CITIES; fromIndex++) {
        for (int toIndex = 0; toIndex < NUM_CITIES; toIndex++) {
            if (fromIndex == toIndex) continue;

            double routeFare = 1800.0;
            if (CITIES[fromIndex] == "Karachi" || CITIES[toIndex] == "Karachi") {
                routeFare = 5800.0;
            } else if ((CITIES[fromIndex] == "Islamabad" && CITIES[toIndex] == "Peshawar") ||
                       (CITIES[fromIndex] == "Peshawar" && CITIES[toIndex] == "Islamabad")) {
                routeFare = 1100.0;
            } else if ((CITIES[fromIndex] == "Islamabad" && CITIES[toIndex] == "Lahore") ||
                       (CITIES[fromIndex] == "Lahore" && CITIES[toIndex] == "Islamabad")) {
                routeFare = 2100.0;
            } else if (CITIES[fromIndex] == "Multan" || CITIES[toIndex] == "Multan") {
                routeFare = 2600.0;
            }

            // add 2 departures per day from 1 December 2026 to 31 December 2026
            for (int day = 1; day <= 31; day++) {
                for (int slot = 0; slot < 2; slot++) {
                    if (scheduleCount >= MAX_SCHEDULES) break;

                    BusSchedule& bus = schedules[scheduleCount++];
                    bus.scheduleId = nextId++;
                    int companyIndex = (fromIndex + toIndex + day + slot) % NUM_COMPANIES;
                    bus.busName = BUS_COMPANIES[companyIndex];
                    bus.fromCity = CITIES[fromIndex];
                    bus.toCity = CITIES[toIndex];
                    bus.travelDate = { day, 12, 2026 };
                    bus.departureTime = depTimes[(slot + day) % 3];
                    bus.arrivalTime = arrTimes[(slot + day) % 3];
                    bus.baseFare = routeFare + (companyIndex * 100.0);
                    bus.availableSeats = TOTAL_SEATS;
                    setupSeatMap(bus.seatMap);
                }
            }
        }
    }
}

// helper functions for ticket and receipt filenames
string getETicketFilename(int ticketId) {
    return "eticket_" + to_string(ticketId) + ".txt";
}

string getReceiptFilename(int ticketId) {
    return "receipt_" + to_string(ticketId) + ".txt";
}

// helper to mark an array of seats as booked ('X') on a specific schedule
void markSeatsBooked(BusSchedule schedules[], int scheduleCount, int scheduleId,
                     const int seatNumbers[], int seatCount) {
    int busIndex = findScheduleById(schedules, scheduleCount, scheduleId);
    if (busIndex == -1) return;

    for (int s = 0; s < seatCount; s++) {
        int row = 0, col = 0;
        if (seatNumberToRowCol(seatNumbers[s], row, col)) {
            if (schedules[busIndex].seatMap[row][col] == 'O') {
                schedules[busIndex].seatMap[row][col] = 'X';
                schedules[busIndex].availableSeats--;
            }
        }
    }
}

// helper to release an array of seats back to open ('O') on a specific schedule
void releaseBookedSeats(BusSchedule schedules[], int scheduleCount, int scheduleId,
                        const int seatNumbers[], int seatCount) {
    int busIndex = findScheduleById(schedules, scheduleCount, scheduleId);
    if (busIndex == -1) return;

    for (int s = 0; s < seatCount; s++) {
        int row = 0, col = 0;
        if (seatNumberToRowCol(seatNumbers[s], row, col)) {
            if (schedules[busIndex].seatMap[row][col] == 'X') {
                schedules[busIndex].seatMap[row][col] = 'O';
                schedules[busIndex].availableSeats++;
            }
        }
    }
}

// reloads previously booked tickets and seats (departure + return) from all_bookings.txt on startup
void loadExistingBookings(BusSchedule schedules[], int scheduleCount,
                          BookingRecord bookings[], int& bookingCount) {
    bookingCount = 0;
    ifstream masterFile(ALL_BOOKINGS_FILE.c_str());
    if (!masterFile.is_open()) return; // no previous bookings yet

    bool readingTicket = false;
    BookingRecord currentRecord;
    currentRecord.ticketId = -1;
    currentRecord.scheduleId = -1;
    currentRecord.returnScheduleId = -1;
    currentRecord.seatCount = 0;
    currentRecord.returnSeatCount = 0;

    string line;
    while (getline(masterFile, line)) {
        string cleaned = trimText(line);
        if (cleaned.empty()) continue;

        // check if a ticket was cancelled in the master record
        size_t cancelPos = cleaned.find("*** TICKET ID ");
        if (cancelPos != string::npos && cleaned.find("CANCELLED") != string::npos) {
            if (readingTicket && currentRecord.ticketId != -1 &&
                currentRecord.scheduleId != -1 && currentRecord.seatCount > 0 &&
                bookingCount < MAX_BOOKINGS) {
                bookings[bookingCount++] = currentRecord;
            }
            readingTicket = false;

            size_t numStart = cancelPos + 14; // length of "*** TICKET ID "
            size_t numEnd = cleaned.find(' ', numStart);
            int cancelledId = 0;
            if (numEnd != string::npos &&
                stringToInt(cleaned.substr(numStart, numEnd - numStart), cancelledId)) {
                for (int i = 0; i < bookingCount; i++) {
                    if (bookings[i].ticketId == cancelledId) {
                        for (int j = i; j < bookingCount - 1; j++) {
                            bookings[j] = bookings[j + 1];
                        }
                        bookingCount--;
                        break;
                    }
                }
            }
            continue;
        }

        // start reading a new ticket record
        if (cleaned.find("Ticket ID") == 0) {
            if (readingTicket && currentRecord.ticketId != -1 &&
                currentRecord.scheduleId != -1 && currentRecord.seatCount > 0 &&
                bookingCount < MAX_BOOKINGS) {
                bookings[bookingCount++] = currentRecord;
            }

            int parsedId = 0;
            if (getIntAfterColon(cleaned, parsedId)) {
                currentRecord.ticketId = parsedId;
                currentRecord.scheduleId = -1;
                currentRecord.returnScheduleId = -1;
                currentRecord.seatCount = 0;
                currentRecord.returnSeatCount = 0;
                readingTicket = true;
            }
            continue;
        }

        if (readingTicket) {
            if (cleaned.find("Schedule ID") == 0) {
                int parsedSched = 0;
                if (getIntAfterColon(cleaned, parsedSched)) {
                    currentRecord.scheduleId = parsedSched;
                }
            } else if (cleaned.find("Return Schedule ID") == 0) {
                int parsedRetSched = 0;
                if (getIntAfterColon(cleaned, parsedRetSched)) {
                    currentRecord.returnScheduleId = parsedRetSched;
                }
            } else if (cleaned.find("Seat Number") == 0) {
                int parsedSeat = 0;
                if (getIntAfterColon(cleaned, parsedSeat) &&
                    currentRecord.seatCount < MAX_PASSENGERS) {
                    currentRecord.seatNumbers[currentRecord.seatCount++] = parsedSeat;
                }
            } else if (cleaned.find("Return Seat No.") == 0) {
                int parsedRetSeat = 0;
                if (getIntAfterColon(cleaned, parsedRetSeat) &&
                    currentRecord.returnSeatCount < MAX_PASSENGERS) {
                    currentRecord.returnSeatNumbers[currentRecord.returnSeatCount++] = parsedRetSeat;
                }
            } else if (cleaned.find("==========") == 0 &&
                       currentRecord.scheduleId != -1 && currentRecord.seatCount > 0) {
                // reached the bottom border of this ticket block
                if (bookingCount < MAX_BOOKINGS) {
                    bookings[bookingCount++] = currentRecord;
                }
                readingTicket = false;
            }
        }
    }

    // save last ticket if file ended right after it
    if (readingTicket && currentRecord.ticketId != -1 &&
        currentRecord.scheduleId != -1 && currentRecord.seatCount > 0 &&
        bookingCount < MAX_BOOKINGS) {
        bookings[bookingCount++] = currentRecord;
    }
    masterFile.close();

    // keep only tickets whose E-Ticket file still exists in the folder
    int validCount = 0;
    for (int i = 0; i < bookingCount; i++) {
        ifstream checkTicket(getETicketFilename(bookings[i].ticketId).c_str());
        if (checkTicket.is_open()) {
            checkTicket.close();
            bookings[validCount++] = bookings[i];
        }
    }
    bookingCount = validCount;

    // mark all previously booked departure AND return seats as taken ('X')
    for (int i = 0; i < bookingCount; i++) {
        markSeatsBooked(schedules, scheduleCount, bookings[i].scheduleId,
                        bookings[i].seatNumbers, bookings[i].seatCount);

        if (bookings[i].returnScheduleId != -1 && bookings[i].returnSeatCount > 0) {
            markSeatsBooked(schedules, scheduleCount, bookings[i].returnScheduleId,
                            bookings[i].returnSeatNumbers, bookings[i].returnSeatCount);
        }
    }
}

// creates a unique 6-digit ticket ID and verifies it using binary search
int generateUniqueTicketID(const BookingRecord bookings[], int bookingCount) {
    int existingIds[MAX_BOOKINGS];
    for (int i = 0; i < bookingCount; i++) {
        existingIds[i] = bookings[i].ticketId;
    }
    bubbleSortTicketIDs(existingIds, bookingCount);

    int candidateId = 0;
    int attempts = 0;
    do {
        candidateId = getRandomNumber(100000, 999999);
        attempts++;
    } while (binarySearchTicketID(existingIds, bookingCount, candidateId) != -1 && attempts < 10000);

    return candidateId;
}

// saves payment receipt to a separate txt file with clean space-aligned formatting
void savePaymentReceipt(int ticketId, const BusSchedule& depBus, const BusSchedule* retBus,
                        TripType tripType, PaymentMethod payMethod, const string& paymentRef,
                        int passengerCount, double subtotal, double specialDiscount,
                        double roundTripDiscount, double mealCharges, double taxAmount,
                        double grandTotal) {
    string filename = getReceiptFilename(ticketId);
    ofstream receiptFile(filename.c_str());
    if (!receiptFile.is_open()) {
        throw string("Could not create payment receipt file: " + filename);
    }

    receiptFile << "====================================================================\n";
    receiptFile << "                     BUS TICKET PAYMENT RECEIPT                     \n";
    receiptFile << "====================================================================\n";
    receiptFile << "Receipt / Ticket ID : " << ticketId << "\n";
    receiptFile << "Payment Method      : " << paymentMethodToString(payMethod) << "\n";
    receiptFile << "Payment Reference   : " << paymentRef << "\n";
    receiptFile << "Payment Status      : PAID\n";
    receiptFile << "--------------------------------------------------------------------\n";
    receiptFile << "Trip Type           : " << (tripType == ROUND_TRIP ? "Roundtrip" : "One-Way") << "\n";
    receiptFile << "No. of Passengers   : " << passengerCount << "\n";
    receiptFile << "Departure Bus       : " << depBus.busName << " (" << depBus.fromCity << " -> " << depBus.toCity << ")\n";
    receiptFile << "Departure Date      : " << formatDate(depBus.travelDate) << " (" << depBus.departureTime << ")\n";
    if (tripType == ROUND_TRIP && retBus != nullptr) {
        receiptFile << "Return Bus          : " << retBus->busName << " (" << retBus->fromCity << " -> " << retBus->toCity << ")\n";
        receiptFile << "Return Date         : " << formatDate(retBus->travelDate) << " (" << retBus->departureTime << ")\n";
    }
    receiptFile << "--------------------------------------------------------------------\n";
    receiptFile << "Base Ticket Fare                :  PKR " << formatMoney(subtotal) << "\n";
    receiptFile << "Special Passenger Discount      : -PKR " << formatMoney(specialDiscount) << "\n";
    receiptFile << "Roundtrip Discount (5%)         : -PKR " << formatMoney(roundTripDiscount) << "\n";
    receiptFile << "In-Bus Meal Charges             :  PKR " << formatMoney(mealCharges) << "\n";
    receiptFile << "Service Tax (5%)                :  PKR " << formatMoney(taxAmount) << "\n";
    receiptFile << "--------------------------------------------------------------------\n";
    receiptFile << "TOTAL AMOUNT PAID               :  PKR " << formatMoney(grandTotal) << "\n";
    receiptFile << "====================================================================\n";
    receiptFile << "         Thank you for traveling with us! Have a safe trip.         \n";
    receiptFile << "====================================================================\n";
    receiptFile.close();
}

// builds the E-Ticket text for displaying on screen and saving to eticket & all_bookings files
string buildETicketText(int ticketId, const BusSchedule& depBus, const BusSchedule* retBus,
                        TripType tripType, const Passenger* passengers,
                        int passengerCount, PaymentMethod payMethod, double grandTotal) {
    ostringstream ticket;
    ticket << "====================================================================\n";
    ticket << "                       OFFICIAL BUS E-TICKET                        \n";
    ticket << "====================================================================\n";
    ticket << "Ticket ID          : " << ticketId << "\n";
    ticket << "Trip Type          : " << (tripType == ROUND_TRIP ? "Roundtrip" : "One-Way") << "\n";
    ticket << "Schedule ID        : " << depBus.scheduleId << "\n";
    ticket << "Bus Operator       : " << depBus.busName << "\n";
    ticket << "Departure Route    : " << depBus.fromCity << " -> " << depBus.toCity << "\n";
    ticket << "Departure Date     : " << formatDate(depBus.travelDate) << "\n";
    ticket << "Departure Time     : " << depBus.departureTime << "   |   Arrival: " << depBus.arrivalTime << "\n";
    if (tripType == ROUND_TRIP && retBus != nullptr) {
        ticket << "--------------------------------------------------------------------\n";
        ticket << "Return Schedule ID : " << retBus->scheduleId << "\n";
        ticket << "Return Bus         : " << retBus->busName << "\n";
        ticket << "Return Route       : " << retBus->fromCity << " -> " << retBus->toCity << "\n";
        ticket << "Return Date        : " << formatDate(retBus->travelDate) << "\n";
        ticket << "Return Time        : " << retBus->departureTime << "   |   Arrival: " << retBus->arrivalTime << "\n";
    }
    ticket << "--------------------------------------------------------------------\n";
    ticket << "Payment Method     : " << paymentMethodToString(payMethod) << " (CONFIRMED)\n";
    ticket << "Total Fare Paid    : PKR " << formatMoney(grandTotal) << "\n";
    ticket << "--------------------------------------------------------------------\n";
    ticket << "DEPARTURE ROUTE STOPS & TIMINGS:\n";

    BusStop depStops[MAX_STOPS];
    int depStopCount = getStopsForRoute(depBus.fromCity, depBus.toCity,
                                        depBus.departureTime, depBus.arrivalTime, depStops);
    for (int i = 0; i < depStopCount; i++) {
        int gap = 45 - static_cast<int>(depStops[i].terminalName.length());
        if (gap < 2) gap = 2;
        ticket << "  " << (i + 1) << ". " << depStops[i].terminalName
               << string(gap, ' ') << "[" << depStops[i].time << "]\n";
    }

    if (tripType == ROUND_TRIP && retBus != nullptr) {
        ticket << "--------------------------------------------------------------------\n";
        ticket << "RETURN ROUTE STOPS & TIMINGS:\n";
        BusStop retStops[MAX_STOPS];
        int retStopCount = getStopsForRoute(retBus->fromCity, retBus->toCity,
                                            retBus->departureTime, retBus->arrivalTime, retStops);
        for (int i = 0; i < retStopCount; i++) {
            int gap = 45 - static_cast<int>(retStops[i].terminalName.length());
            if (gap < 2) gap = 2;
            ticket << "  " << (i + 1) << ". " << retStops[i].terminalName
                   << string(gap, ' ') << "[" << retStops[i].time << "]\n";
        }
    }

    ticket << "--------------------------------------------------------------------\n";
    ticket << "PASSENGER DETAILS (" << passengerCount << " Passenger/s):\n";
    for (int i = 0; i < passengerCount; i++) {
        string mealText = "No";
        if (passengers[i].wantsMeal) {
            mealText = (tripType == ROUND_TRIP) ? "Yes (+PKR 500 per leg)" : "Yes (+PKR 500)";
        }

        ticket << "  Passenger #" << (i + 1) << ":\n";
        ticket << "    Name              : " << passengers[i].name << "\n";
        ticket << "    Age / Gender      : " << passengers[i].age << " / "
               << genderToString(passengers[i].gender) << "\n";
        ticket << "    CNIC              : " << passengers[i].cnic << "\n";
        ticket << "    Seat Number       : " << (passengers[i].seatNumber < 10 ? "0" : "")
               << passengers[i].seatNumber << "\n";
        if (tripType == ROUND_TRIP) {
            ticket << "    Return Seat No.   : " << (passengers[i].returnSeatNumber < 10 ? "0" : "")
                   << passengers[i].returnSeatNumber << "\n";
        }
        ticket << "    Special / Disab.  : " << (passengers[i].isSpecial ? "Yes (20% Discount)" : "No") << "\n";
        ticket << "    In-Bus Meal       : " << mealText << "\n";
        if (i + 1 < passengerCount) ticket << "\n";
    }
    ticket << "====================================================================\n";
    return ticket.str();
}

// saves individual E-Ticket file and appends to all_bookings.txt
void saveETicketFiles(int ticketId, const string& ticketContent) {
    string singleFile = getETicketFilename(ticketId);
    ofstream ticketFile(singleFile.c_str());
    if (!ticketFile.is_open()) {
        throw string("Could not create E-Ticket file: " + singleFile);
    }
    ticketFile << ticketContent;
    ticketFile.close();

    ofstream masterFile(ALL_BOOKINGS_FILE.c_str(), ios::app);
    if (!masterFile.is_open()) {
        throw string("Could not open master booking file: " + ALL_BOOKINGS_FILE);
    }
    masterFile << ticketContent << "\n";
    masterFile.close();
}

// option 1: complete ticket booking workflow
void bookTicket(BusSchedule schedules[], int scheduleCount,
                BookingRecord bookings[], int& bookingCount) {
    displayHeader("TICKET BOOKING SYSTEM", "Book One-Way or Roundtrip Bus Tickets");

    if (bookingCount >= MAX_BOOKINGS) {
        cout << "  [Error] Maximum booking limit reached.\n";
        pauseScreen();
        return;
    }

    // step 1: trip type
    cout << "Select Trip Type:\n";
    cout << "  1. One-Way\n";
    cout << "  2. Roundtrip (5% Roundtrip Discount!)\n";
    int tripChoice = getValidInt("Enter choice (1-2): ", 1, 2);
    TripType tripType = (tripChoice == 2) ? ROUND_TRIP : ONE_WAY;

    // step 2: number of passengers
    int passengerCount = getValidInt("\nEnter Number of Passengers (1-10): ", 1, MAX_PASSENGERS);

    // step 3: city selection
    cout << "\nAvailable Cities:\n";
    for (int i = 0; i < NUM_CITIES; i++) {
        cout << "  " << (i + 1) << ". " << CITIES[i] << "\n";
    }
    int fromIndex = getValidInt("Select Departure City (1-6): ", 1, NUM_CITIES) - 1;
    int toIndex = -1;
    while (true) {
        toIndex = getValidInt("Select Destination City (1-6): ", 1, NUM_CITIES) - 1;
        if (toIndex == fromIndex) {
            cout << "  [Error] Destination city cannot be the same as Departure city.\n";
        } else {
            break;
        }
    }
    string fromCity = CITIES[fromIndex];
    string toCity   = CITIES[toIndex];

    // step 4: travel date selection (entire December 2026: 1-31)
    cout << "\n(Note: Ticket booking is available only for December 2026.)\n";
    int depDay = getValidInt("Enter Departure Date (1-31): ", 1, 31);
    Date depDate = { depDay, 12, 2026 };

    Date returnDate = depDate;
    if (tripType == ROUND_TRIP) {
        while (true) {
            int retDay = getValidInt("Enter Return Date (1-31): ", 1, 31);
            if (retDay < depDay) {
                cout << "  [Error] Return date cannot be earlier than Departure date.\n";
            } else {
                returnDate = { retDay, 12, 2026 };
                break;
            }
        }
    }

    // step 5: select departure bus (From -> To)
    int depSchedIndex = selectBusSchedule(schedules, scheduleCount, fromCity, toCity,
                                          depDate, passengerCount, "DEPARTURE");
    if (depSchedIndex == -1) {
        cout << "Booking cancelled. Returning to Main Menu.\n";
        pauseScreen();
        return;
    }
    BusSchedule& depBus = schedules[depSchedIndex];
    displayStopsForBus(depBus, "Departure");

    // step 6: for roundtrip, separately select return bus (To -> From)
    BusSchedule* retBus = nullptr;
    if (tripType == ROUND_TRIP) {
        int retSchedIndex = selectBusSchedule(schedules, scheduleCount, toCity, fromCity,
                                              returnDate, passengerCount, "RETURN");
        if (retSchedIndex == -1) {
            cout << "Booking cancelled. Returning to Main Menu.\n";
            pauseScreen();
            return;
        }
        retBus = &schedules[retSchedIndex];
        displayStopsForBus(*retBus, "Return");
    }

    // step 7: take passenger info and seat selection using dynamic memory
    Passenger* passengers = nullptr;
    try {
        passengers = new Passenger[passengerCount];

        // temporary copies of seat maps so changes only apply after payment
        char tempDepSeatMap[SEAT_ROWS][SEAT_COLS];
        char tempRetSeatMap[SEAT_ROWS][SEAT_COLS];
        for (int row = 0; row < SEAT_ROWS; row++) {
            for (int col = 0; col < SEAT_COLS; col++) {
                tempDepSeatMap[row][col] = depBus.seatMap[row][col];
                if (retBus != nullptr) {
                    tempRetSeatMap[row][col] = retBus->seatMap[row][col];
                }
            }
        }

        for (int i = 0; i < passengerCount; i++) {
            cout << "\n--- Enter Details for Passenger #" << (i + 1) << " ---\n";
            passengers[i].name = getNonEmptyInput("  Full Name: ");
            passengers[i].age  = getNonNegativeInt("  Age: ");
            passengers[i].cnic = getValidCNIC("  CNIC (13 digits, e.g. 35202-1234567-1): ");

            updateRandomSeed(passengers[i].name + passengers[i].cnic + to_string(bookingCount + i));

            cout << "  Gender: 1. Male  2. Female  3. Other\n";
            int genderChoice = getValidInt("  Select Gender (1-3): ", 1, 3);
            passengers[i].gender = static_cast<Gender>(genderChoice);

            char specialChoice = getYesNo("  Disability / Special Passenger? (20% discount) [Y/N]: ");
            passengers[i].isSpecial = (specialChoice == 'Y');

            string mealPrompt = (tripType == ROUND_TRIP)
                ? "  Add In-Bus Meal? (+PKR 500 per leg) [Y/N]: "
                : "  Add In-Bus Meal? (+PKR 500) [Y/N]: ";
            char mealChoice = getYesNo(mealPrompt);
            passengers[i].wantsMeal = (mealChoice == 'Y');

            // pick departure seat
            passengers[i].seatNumber = pickSeatFromMap(tempDepSeatMap, depBus,
                                                       "DEPARTURE", passengers[i].name);

            // pick separate return seat if roundtrip
            if (tripType == ROUND_TRIP && retBus != nullptr) {
                passengers[i].returnSeatNumber = pickSeatFromMap(tempRetSeatMap, *retBus,
                                                                 "RETURN", passengers[i].name);
            } else {
                passengers[i].returnSeatNumber = 0;
            }
        }

        // step 8: calculate and print fare summary
        double retFare = (retBus != nullptr) ? retBus->baseFare : 0.0;
        double subtotal = 0, specialDiscount = 0, roundTripDiscount = 0, mealCharges = 0, taxAmount = 0;
        double grandTotal = calculateFare(depBus.baseFare, retFare, passengerCount, tripType,
                                          passengers, subtotal, specialDiscount,
                                          roundTripDiscount, mealCharges, taxAmount);

        displayHeader("BOOKING SUMMARY & FARE BREAKDOWN");
        cout << "  Trip Type           : " << (tripType == ROUND_TRIP ? "Roundtrip" : "One-Way") << "\n";
        cout << "  Departure Bus       : " << depBus.busName << " (" << depBus.fromCity << " -> " << depBus.toCity << ")\n";
        cout << "  Departure Date      : " << formatDate(depBus.travelDate) << " at " << depBus.departureTime << "\n";
        if (tripType == ROUND_TRIP && retBus != nullptr) {
            cout << "  Return Bus          : " << retBus->busName << " (" << retBus->fromCity << " -> " << retBus->toCity << ")\n";
            cout << "  Return Date         : " << formatDate(retBus->travelDate) << " at " << retBus->departureTime << "\n";
        }
        cout << "  Passengers & Seats  : ";
        for (int i = 0; i < passengerCount; i++) {
            cout << passengers[i].name << " (Dep: " << passengers[i].seatNumber;
            if (tripType == ROUND_TRIP) {
                cout << ", Ret: " << passengers[i].returnSeatNumber;
            }
            cout << ")";
            if (i + 1 < passengerCount) cout << ", ";
        }
        cout << "\n--------------------------------------------------------------------\n";
        cout << "  Base Fare Subtotal               :  PKR " << formatMoney(subtotal) << "\n";
        cout << "  Special Passenger Discount (20%) : -PKR " << formatMoney(specialDiscount) << "\n";
        cout << "  Roundtrip Discount (5%)          : -PKR " << formatMoney(roundTripDiscount) << "\n";
        cout << "  In-Bus Meal Charges              :  PKR " << formatMoney(mealCharges) << "\n";
        cout << "  Service Tax (5%)                 :  PKR " << formatMoney(taxAmount) << "\n";
        cout << "--------------------------------------------------------------------\n";
        cout << "  GRAND TOTAL PAYABLE              :  PKR " << formatMoney(grandTotal) << "\n";
        cout << "====================================================================\n";

        // step 9: booking confirmation
        char confirm = getYesNo("\nConfirm this booking and proceed to payment? (Y/N): ");
        if (confirm == 'N') {
            cout << "\nBooking cancelled. No seats were charged.\n";
            delete[] passengers;
            passengers = nullptr;
            pauseScreen();
            return;
        }

        // step 10: payment menu
        displayHeader("FINAL PAYMENT SYSTEM");
        cout << "  Amount Due: PKR " << formatMoney(grandTotal) << "\n\n";
        cout << "  Select Payment Method:\n";
        cout << "    1. Cash at Terminal\n";
        cout << "    2. Credit / Debit Card\n";
        cout << "    3. JazzCash\n";
        cout << "    4. EasyPaisa\n";

        int paymentChoice = getValidInt("  Enter choice (1-4): ", 1, 4);
        PaymentMethod payMethod = static_cast<PaymentMethod>(paymentChoice);
        string paymentRef = "";

        switch (payMethod) {
            case CASH:
                paymentRef = "CASH-" + to_string(getRandomNumber(10000, 99999));
                cout << "  [OK] Cash payment verified at counter.\n";
                break;
            case CARD: {
                string cardNumber;
                while (true) {
                    cardNumber = getNonEmptyInput("  Enter 16-digit Card Number: ");
                    bool allDigits = (cardNumber.length() == 16);
                    for (size_t i = 0; i < cardNumber.length() && allDigits; i++) {
                        if (!isdigit(static_cast<unsigned char>(cardNumber[i]))) allDigits = false;
                    }
                    if (allDigits) break;
                    cout << "  [Error] Card number must be exactly 16 digits.\n";
                }
                paymentRef = "CARD-XXXX-" + cardNumber.substr(12, 4);
                break;
            }
            case JAZZCASH:
            case EASYPAISA: {
                string mobileNumber;
                while (true) {
                    mobileNumber = getNonEmptyInput("  Enter 11-digit Mobile Account Number (03XXXXXXXXX): ");
                    bool validMobile = (mobileNumber.length() == 11 && mobileNumber[0] == '0' && mobileNumber[1] == '3');
                    for (size_t i = 0; i < mobileNumber.length() && validMobile; i++) {
                        if (!isdigit(static_cast<unsigned char>(mobileNumber[i]))) validMobile = false;
                    }
                    if (validMobile) break;
                    cout << "  [Error] Enter a valid 11-digit Pakistani mobile number starting with 03.\n";
                }
                paymentRef = (payMethod == JAZZCASH ? "JC-" : "EP-") + mobileNumber;
                break;
            }
        }

        // step 11: commit departure & return seats, generate ID, and save files
        int ticketId = generateUniqueTicketID(bookings, bookingCount);

        for (int row = 0; row < SEAT_ROWS; row++) {
            for (int col = 0; col < SEAT_COLS; col++) {
                depBus.seatMap[row][col] = tempDepSeatMap[row][col];
                if (retBus != nullptr) {
                    retBus->seatMap[row][col] = tempRetSeatMap[row][col];
                }
            }
        }
        depBus.availableSeats -= passengerCount;
        if (retBus != nullptr) {
            retBus->availableSeats -= passengerCount;
        }

        savePaymentReceipt(ticketId, depBus, retBus, tripType, payMethod, paymentRef,
                           passengerCount, subtotal, specialDiscount, roundTripDiscount,
                           mealCharges, taxAmount, grandTotal);

        string ticketText = buildETicketText(ticketId, depBus, retBus, tripType,
                                             passengers, passengerCount, payMethod, grandTotal);
        saveETicketFiles(ticketId, ticketText);

        // store active booking (both legs) in program memory
        BookingRecord& record = bookings[bookingCount++];
        record.ticketId         = ticketId;
        record.scheduleId       = depBus.scheduleId;
        record.returnScheduleId = (retBus != nullptr) ? retBus->scheduleId : -1;
        record.seatCount        = passengerCount;
        record.returnSeatCount  = (retBus != nullptr) ? passengerCount : 0;
        for (int i = 0; i < passengerCount; i++) {
            record.seatNumbers[i] = passengers[i].seatNumber;
            if (retBus != nullptr) {
                record.returnSeatNumbers[i] = passengers[i].returnSeatNumber;
            }
        }

        cout << "\n" << ticketText;
        cout << "\n  [SUCCESS] Booking Finalized!\n";
        cout << "  -> E-Ticket saved to        : " << getETicketFilename(ticketId) << "\n";
        cout << "  -> Payment Receipt saved to : " << getReceiptFilename(ticketId) << "\n";
        cout << "  -> Record appended to       : " << ALL_BOOKINGS_FILE << "\n";
        cout << "  -> Seat availability updated in system.\n";

        // free allocated memory
        delete[] passengers;
        passengers = nullptr;
    } catch (const string& errorMessage) {
        cerr << "\n  [System Error] " << errorMessage << "\n";
        delete[] passengers;
    } catch (...) {
        cerr << "\n  [Error] Unexpected error occurred during booking.\n";
        delete[] passengers;
    }

    pauseScreen();
}

// option 2: shows routes and stops for each bus company
void showAvailableBusesAndRoutes() {
    CompanyRoute companyRoutes[NUM_COMPANIES] = {
        {
            "Daewoo Express",
            "Peshawar -> Islamabad -> Lahore -> Multan -> Karachi",
            6,
            {
                { "Peshawar (Haji Camp Terminal)", "06:00 AM" },
                { "Islamabad (EMEA / Motorway Chowk)", "08:30 AM" },
                { "Kallar Kahar Rest Area", "10:15 AM" },
                { "Lahore (Thokar Niaz Baig Terminal)", "01:00 PM" },
                { "Multan (Khanewal Road Terminal)", "05:30 PM" },
                { "Karachi (Sohrab Goth Terminal)", "06:00 AM (+1 Day)" }
            }
        },
        {
            "Faisal Movers",
            "Islamabad -> Faisalabad -> Multan -> Karachi",
            5,
            {
                { "Islamabad (Faizabad / 26 No. Terminal)", "07:00 AM" },
                { "Pindi Bhattian Service Area", "09:45 AM" },
                { "Faisalabad (Sargodha Road Terminal)", "11:15 AM" },
                { "Multan (Vehari Chowk Terminal)", "02:45 PM" },
                { "Karachi (Al-Asif Square Terminal)", "03:30 AM (+1 Day)" }
            }
        },
        {
            "Skyways",
            "Peshawar -> Islamabad -> Lahore",
            5,
            {
                { "Peshawar (Ring Road Terminal)", "07:30 AM" },
                { "Swabi Motorway Interchange", "08:45 AM" },
                { "Islamabad (Faizabad Terminal)", "10:00 AM" },
                { "Bhera Service Area (M-2)", "12:15 PM" },
                { "Lahore (Band Road Terminal)", "02:30 PM" }
            }
        },
        {
            "Kohistan Express",
            "Islamabad -> Lahore -> Faisalabad -> Multan",
            5,
            {
                { "Islamabad (Pirwadhai / M-2 Terminal)", "08:00 AM" },
                { "Kallar Kahar Service Area", "09:45 AM" },
                { "Lahore (Thokar Niaz Baig)", "12:30 PM" },
                { "Faisalabad (Abdullahpur Terminal)", "02:45 PM" },
                { "Multan (General Bus Stand)", "06:15 PM" }
            }
        },
        {
            "Road Master",
            "Lahore -> Islamabad -> Peshawar",
            5,
            {
                { "Lahore (Thokar Niaz Baig Terminal)", "09:00 AM" },
                { "Bhera Service Area (M-2)", "11:15 AM" },
                { "Islamabad (26 No. Chungi Terminal)", "01:30 PM" },
                { "Burhan / Attock Interchange", "02:30 PM" },
                { "Peshawar (Saddar / Ring Road Terminal)", "04:00 PM" }
            }
        }
    };

    displayHeader("AVAILABLE BUSES & ROUTES", "Select a Bus Operator to View City-Wise Stops");

    for (int i = 0; i < NUM_COMPANIES; i++) {
        cout << "  " << (i + 1) << ") " << BUS_COMPANIES[i] << "\n";
    }
    cout << "  0) Return to Main Menu\n";

    int choice = getValidInt("\nEnter Bus Number (1-5, or 0 to go back): ", 0, NUM_COMPANIES);
    if (choice == 0) return;

    const CompanyRoute& selectedRoute = companyRoutes[choice - 1];

    // show bus operator name in uppercase in header
    displayHeader(toUpperCase(selectedRoute.companyName),
                  "Corridor: " + selectedRoute.routeTitle);

    cout << "  City-Wise Stops & Timings:\n";
    cout << "--------------------------------------------------------------------\n";
    cout << "  Stop#\tCity / Terminal\t\t\t\tTime\n";
    cout << "--------------------------------------------------------------------\n";

    for (int i = 0; i < selectedRoute.stopCount; i++) {
        const string& stopName = selectedRoute.stops[i].terminalName;
        string tabs = (stopName.length() < 24) ? "\t\t\t" : ((stopName.length() < 32) ? "\t\t" : "\t");
        cout << "  " << (i + 1) << "\t" << stopName << tabs << selectedRoute.stops[i].time << "\n";
    }
    cout << "--------------------------------------------------------------------\n";
    pauseScreen();
}

// prints all active ticket IDs sorted in ascending order
void displayBookedTicketIDs(const BookingRecord bookings[], int bookingCount, int sortedIds[]) {
    for (int i = 0; i < bookingCount; i++) {
        sortedIds[i] = bookings[i].ticketId;
    }
    bubbleSortTicketIDs(sortedIds, bookingCount);

    cout << "  Currently Booked Ticket IDs (" << bookingCount << "):\n";
    cout << "--------------------------------------------------------------------\n";
    for (int i = 0; i < bookingCount; i++) {
        cout << "    [" << (i + 1) << "] Ticket ID: " << sortedIds[i] << "\n";
    }
    cout << "--------------------------------------------------------------------\n";
}

// option 3: view a booked E-Ticket from its txt file
void viewBookedTickets(const BookingRecord bookings[], int bookingCount) {
    displayHeader("VIEW BOOKED TICKETS");

    if (bookingCount == 0) {
        cout << "  No booked tickets found in the system.\n";
        pauseScreen();
        return;
    }

    int sortedIds[MAX_BOOKINGS];
    displayBookedTicketIDs(bookings, bookingCount, sortedIds);

    int searchId = getValidInt("Enter Ticket ID to view details (or 0 to go back): ", 0, 999999);
    if (searchId == 0) return;

    if (binarySearchTicketID(sortedIds, bookingCount, searchId) == -1) {
        cout << "\n  [Error] Ticket ID " << searchId << " not found.\n";
        pauseScreen();
        return;
    }

    string filename = getETicketFilename(searchId);
    ifstream ticketFile(filename.c_str());
    if (!ticketFile.is_open()) {
        cout << "\n  [Error] Could not open E-Ticket file (" << filename << ").\n";
        pauseScreen();
        return;
    }

    cout << "\n";
    string line;
    while (getline(ticketFile, line)) {
        cout << line << "\n";
    }
    ticketFile.close();
    pauseScreen();
}

// option 4: cancel ticket, free both departure and return seats, and delete E-Ticket file
void cancelTicket(BusSchedule schedules[], int scheduleCount,
                  BookingRecord bookings[], int& bookingCount) {
    displayHeader("CANCEL BOOKED TICKET");

    if (bookingCount == 0) {
        cout << "  No active booked tickets available to cancel.\n";
        pauseScreen();
        return;
    }

    int sortedIds[MAX_BOOKINGS];
    displayBookedTicketIDs(bookings, bookingCount, sortedIds);

    int targetId = getValidInt("Enter Ticket ID to cancel (or 0 to go back): ", 0, 999999);
    if (targetId == 0) return;

    if (binarySearchTicketID(sortedIds, bookingCount, targetId) == -1) {
        cout << "\n  [Error] Ticket ID " << targetId << " does not exist.\n";
        pauseScreen();
        return;
    }

    int bookingIndex = -1;
    for (int i = 0; i < bookingCount; i++) {
        if (bookings[i].ticketId == targetId) {
            bookingIndex = i;
            break;
        }
    }

    char confirm = getYesNo("Are you sure you want to CANCEL Ticket ID "
                            + to_string(targetId) + "? (Y/N): ");
    if (confirm == 'N') {
        cout << "\n  Cancellation aborted. Your ticket is still active.\n";
        pauseScreen();
        return;
    }

    try {
        // delete the E-Ticket file
        string eticketFile = getETicketFilename(targetId);
        if (remove(eticketFile.c_str()) != 0) {
            cout << "  [Warning] Could not delete " << eticketFile << ".\n";
        } else {
            cout << "\n  [OK] Deleted E-Ticket file: " << eticketFile << "\n";
        }

        // free booked seats on departure bus (and return bus if roundtrip)
        if (bookingIndex != -1) {
            releaseBookedSeats(schedules, scheduleCount, bookings[bookingIndex].scheduleId,
                               bookings[bookingIndex].seatNumbers, bookings[bookingIndex].seatCount);

            if (bookings[bookingIndex].returnScheduleId != -1 &&
                bookings[bookingIndex].returnSeatCount > 0) {
                releaseBookedSeats(schedules, scheduleCount, bookings[bookingIndex].returnScheduleId,
                                   bookings[bookingIndex].returnSeatNumbers,
                                   bookings[bookingIndex].returnSeatCount);
            }
            cout << "  [OK] Reserved seats released and bus availability updated.\n";

            // shift array left to remove cancelled booking
            for (int i = bookingIndex; i < bookingCount - 1; i++) {
                bookings[i] = bookings[i + 1];
            }
            bookingCount--;
        }

        // write cancellation record in all_bookings.txt
        ofstream masterFile(ALL_BOOKINGS_FILE.c_str(), ios::app);
        if (masterFile.is_open()) {
            masterFile << "====================================================================\n";
            masterFile << "          *** TICKET ID " << targetId << " STATUS UPDATED: CANCELLED ***\n";
            masterFile << "====================================================================\n\n";
            masterFile.close();
        }

        cout << "  [SUCCESS] Ticket ID " << targetId << " has been cancelled.\n";
    } catch (const string& errorMessage) {
        cerr << "  [Error] " << errorMessage << "\n";
    } catch (...) {
        cerr << "  [Error] Unexpected error while cancelling ticket.\n";
    }

    pauseScreen();
}

int main() {
    // allocate bus schedules and booking records dynamically
    BusSchedule* schedules = nullptr;
    BookingRecord* bookings = nullptr;
    int scheduleCount = 0;
    int bookingCount = 0;

    try {
        schedules = new BusSchedule[MAX_SCHEDULES];
        bookings  = new BookingRecord[MAX_BOOKINGS];

        initializeSchedules(schedules, scheduleCount);

        // reload previously booked tickets and seats from all_bookings.txt
        loadExistingBookings(schedules, scheduleCount, bookings, bookingCount);

        // mix heap address and existing bookings into random seed so IDs vary on each run
        randomSeed ^= static_cast<unsigned long>(reinterpret_cast<size_t>(schedules));
        updateRandomSeed(to_string(scheduleCount) + "-" + to_string(bookingCount));
        for (int i = 0; i < bookingCount; i++) {
            updateRandomSeed(to_string(bookings[i].ticketId));
        }
    } catch (...) {
        cerr << "[Startup Error] Failed to allocate memory for schedules.\n";
        delete[] schedules;
        delete[] bookings;
        return 1;
    }

    int menuChoice = 0;
    do {
        displayHeader("BUS TICKET RESERVATION SYSTEM");
        cout << "  MAIN MENU:\n";
        cout << "    1) Ticket Booking\n";
        cout << "    2) Available Buses & Routes\n";
        cout << "    3) View Booked Ticket/s\n";
        cout << "    4) Cancel Ticket\n";
        cout << "    5) Exit\n";
        cout << "--------------------------------------------------------------------\n";

        menuChoice = getValidInt("  Enter your choice (1-5): ", 1, 5);

        switch (menuChoice) {
            case 1:
                bookTicket(schedules, scheduleCount, bookings, bookingCount);
                break;
            case 2:
                showAvailableBusesAndRoutes();
                break;
            case 3:
                viewBookedTickets(bookings, bookingCount);
                break;
            case 4:
                cancelTicket(schedules, scheduleCount, bookings, bookingCount);
                break;
            case 5:
                cout << "\n  Thank you for using the Bus Ticket Reservation System. Goodbye!\n";
                break;
        }
    } while (menuChoice != 5);

    // free dynamically allocated arrays before exit
    delete[] schedules;
    delete[] bookings;
    return 0;
}