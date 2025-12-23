#include <iostream>
#include <vector>
#include <sstream>
#include <algorithm>
#include <optional>
#include <unordered_map>
#include <set>
#include <map>
using namespace std;


// data item representing a single item with ID, status character, and numeric data
class DataItem {
public:
    int id;        
    string status; 
    int data;      
    
    DataItem(int id, const string& status, int data) 
        : id(id), status(status), data(data) {}
    
    // parse DataItem from string format "idStatusData"
    // Checks if the string is valid
    static optional<DataItem> from_string(const string& data_item_str) {
        // non negative integer, uppercase character, non negative integer
        size_t pos = 0;
        // parse id, non negative integer 
        while (pos < data_item_str.length() && isdigit(data_item_str[pos])) {
            ++pos;
        }
        if (pos == 0 || pos >= data_item_str.length()) {
            return nullopt;
        }
        int id = stoi(data_item_str.substr(0, pos));
        if (id < 0) {
            return nullopt;
        }

        // parse status, single uppercase character 
        char status_ch = data_item_str[pos];
        if (!isupper(status_ch) || !isalpha(status_ch)) {
            return nullopt;
        }
        string status(1, status_ch);
        ++pos;

        if (pos >= data_item_str.length()) {
            return nullopt;
        }
        string data_str = data_item_str.substr(pos);
        // parse data, non negative integer
        if (data_str.empty() || any_of(data_str.begin(), data_str.end(), [](char c){ return !isdigit(c); })) {
            return nullopt;
        }
        try {
            int data = stoi(data_str);
            if (data < 0) {
                return nullopt;
            }
            return DataItem(id, status, data);
        } catch (const std::exception&) {
            return nullopt;
        }
    }
};

// event represents either a snapshot or update with timestamp and data items
class Event {
public:
    string event_type;       
    int timestamp;            
    vector<DataItem> items;   
    set<int> ids;           
    
    Event(const string& event_type, int timestamp) 
        : event_type(event_type), timestamp(timestamp) {}

    void add_data_item(const DataItem& item) {
        items.push_back(item);
        ids.insert(item.id);  
    }

    const set<int>& get_ids() const {
        return ids; 
    }

    void print() const {
        cout << "Event Type: " << event_type 
             << ", Timestamp: " << timestamp 
             << ", Items: " << items.size() << endl;
        for (size_t i = 0; i < items.size(); ++i) {
            const DataItem& item = items[i];
            cout << "  Item " << (i + 1) << ": id=" << item.id 
                 << ", status=" << item.status 
                 << ", data=" << item.data << endl;
        }
    }
};

// EventStore organizes events by type and maintains sorted order
class EventStore {
private:
    vector<Event> snapshots;  
    vector<Event> updates;    
    
public:
    // sorts events by timestamp when new events are added
    // eventstore has sorted events by timestamp
    void add_event(const Event& event) {
        if (event.event_type == "S") {
            snapshots.push_back(event);
        } else if (event.event_type == "U") {
            updates.push_back(event);
        }
        sort_events();
    }

    const vector<Event>& get_snapshots() const { return snapshots; }
    const vector<Event>& get_updates() const { return updates; }
    
    void sort_events() {
        sort(snapshots.begin(), snapshots.end(), [](const Event& a, const Event& b) {
            return a.timestamp < b.timestamp;
        });
        sort(updates.begin(), updates.end(), [](const Event& a, const Event& b) {
            return a.timestamp < b.timestamp;
        });
    }
    
    static EventStore from_events(const vector<Event>& events) {
        EventStore store;
        for (const auto& event : events) {
            store.add_event(event);
        }
        return store;
    }
};


// extracts and validates data items from event string after the first comma
// validates that IDs are strictly increasing and unique within the event
// Snapshot can have no data items, Update must have at least one data item
optional<vector<DataItem>> extract_data_items(const string& event_str, const string& event_type) {
    vector<DataItem> data_items;
    
    size_t comma_pos = event_str.find(',');
    
    if (comma_pos == string::npos || comma_pos == event_str.length() - 1) {
        // For S events, empty data items are allowed
        if (event_type == "S") {
            return data_items; 
        }
        // For U events, at least one data item is required
        if (event_type == "U") {
            return nullopt;  
        }
    }
    
    // extract data items string
    string data_items_str = event_str.substr(comma_pos + 1);

    // Split data_items_str by comma
    stringstream data_stream(data_items_str);
    string data_item_str;
    vector<int> ids;
    while (getline(data_stream, data_item_str, ',')) {
        if (!data_item_str.empty()) {
            auto data_item_result = DataItem::from_string(data_item_str);
            if (!data_item_result.has_value()) {
                return nullopt; 
            }
            
            DataItem data_item = data_item_result.value();
            data_items.push_back(data_item);
            ids.push_back(data_item.id);
        }
    }

    // check strictly increasing and unique ids using is_sorted
    if (!is_sorted(ids.begin(), ids.end()) || adjacent_find(ids.begin(), ids.end()) != ids.end()) {
        return nullopt;
    }
    
    return data_items;
}

// extracts timestamp from event string, characters between event type and first comma
// validates that timestamp is non negative integer
optional<int> extract_event_timestamp(const string& event_str) {
    // check if event starts with S or U
    if (event_str.empty() || (event_str[0] != 'S' && event_str[0] != 'U')) {
        return nullopt;
    }

    size_t first_comma = event_str.find(',');
    string event_timestamp_str;
    if (first_comma != string::npos) {
        event_timestamp_str = event_str.substr(1, first_comma - 1);
    } else {
        event_timestamp_str = event_str.substr(1);
    }
    // check if event timestamp does not exist
    if (event_timestamp_str.empty()) {
        return nullopt;
    }

    try {
        int event_timestamp = stoi(event_timestamp_str);
        // check if event timestamp is non negative 
        if (event_timestamp < 0) {
            return nullopt;
        }
        return event_timestamp;
    } catch (const std::exception&) {
        return nullopt;  
    }
}

// parses input string into EventStore, validating format and timestamp ordering
// enforces monotonically increasing timestamps within each event type (S and U separately)
optional<EventStore> parse_events(string &input_str) {
    if (input_str.empty()) {
        return nullopt;
    }
    stringstream input_stream(input_str);
    string event_str;
    EventStore event_store;

    int last_seen_timestamp_S = -1;
    int last_seen_timestamp_U = -1;



    while (getline(input_stream, event_str, ';')) {
        auto event_timestamp = extract_event_timestamp(event_str);
        if(event_timestamp.has_value()){
            int event_time = event_timestamp.value();
            
            // create Event object
            string event_type = (event_str[0] == 'S') ? "S" : "U";
            Event event(event_type, event_time);
            
            // enforce monotonically increasing timestamps per event type
            if (event_type == "S") {
                if (event_time <= last_seen_timestamp_S) {
                    return nullopt;
                }
                last_seen_timestamp_S = event_time;
            } else if (event_type == "U") {
                if (event_time <= last_seen_timestamp_U) {
                    return nullopt;
                }
                last_seen_timestamp_U = event_time;
            }


            auto extracted_data_items = extract_data_items(event_str, event_type);
            if (!extracted_data_items.has_value()) {
                return nullopt; 
            }
            
            // add data items to event
            for (const auto& data_item : extracted_data_items.value()) {
                event.add_data_item(data_item);
            }

            event_store.add_event(event);
        }

    }
    return event_store;
}


// check A
// checks if the current snapshot ids is a superset of all the previous snapshot ids, 
// once an item is added in remote storage, it cannot be deleted, so IDs can
// only persist or grow across snapshots

// check B
// Consecutive Snapshots after the first U, have to be identical as the Updates are montonically increasing
// There is no update received from the remote storage system, that can change the data 
// But if the consecutive Snapshots are before the first U, then the snapshots need not be the same 

// check C
// The current snapshot's data items from the remote storage
// should be validated after applying all prior updates
// to our local version of the data.


bool validate_events(const EventStore& event_store) {
    const vector<Event>& snapshots = event_store.get_snapshots();
    const vector<Event>& updates = event_store.get_updates();
    
    // check A; ID superset property across all snapshots
    for (size_t i = 0; i < snapshots.size(); i++) {
        for (size_t j = i + 1; j < snapshots.size(); j++) {
            const Event& s_t1 = snapshots[i];  
            const Event& s_t2 = snapshots[j]; 
            
            const set<int>& ids_t1 = s_t1.get_ids();
            const set<int>& ids_t2 = s_t2.get_ids();
            
            for (int id : ids_t1) {
                if (ids_t2.find(id) == ids_t2.end()) {
                    cout << " ID " << id << " exists in snapshot S" << s_t1.timestamp 
                         << " but missing in snapshot S" << s_t2.timestamp << " ID superset rule" << endl;
                    return false;
                }
            }
        }
    }

    // check B 
    // Consecutive snapshot coherence check
    if (snapshots.size() > 1) {  // Only check if we have at least 2 snapshots
        for (size_t i = 0; i < snapshots.size() - 1; i++) {
            const Event& s1 = snapshots[i];
            const Event& s2 = snapshots[i + 1];
            
            // Check if both snapshots are after the first update
            bool both_after_first_update = false;
            if (!updates.empty()) {
                int first_update_timestamp = updates[0].timestamp;
                if (s1.timestamp >= first_update_timestamp && s2.timestamp >= first_update_timestamp) {
                    both_after_first_update = true;
                }
            }
            
            if (both_after_first_update) {
                // Check if there's no update between s1 and s2
                bool has_update_between = false;
                for (const Event& update : updates) {
                    if (update.timestamp > s1.timestamp && update.timestamp < s2.timestamp) {
                        has_update_between = true;
                        break;
                    }
                }
                
                if (!has_update_between) {
                    // Consecutive snapshots after first update with no update between must be identical
                    // Build state maps for comparison
                    map<int, pair<string, int>> s1_state, s2_state;
                    for (const DataItem& item : s1.items) {
                        s1_state[item.id] = {item.status, item.data};
                    }
                    for (const DataItem& item : s2.items) {
                        s2_state[item.id] = {item.status, item.data};
                    }
                    
                    // Check if both snapshots have exactly the same content
                    if (s1_state != s2_state) {
                        cout << "Consecutive snapshots S" << s1.timestamp 
                             << " and S" << s2.timestamp << " should be identical, no updates between them" << endl;
                        return false;
                    }
                }
            }
        }
    }
    
    // check C
    for (const Event& snapshot : snapshots) {
        vector<Event> prior_updates;
        // Collect prior updates, less than or equal to snapshot.timestamp
        for (const Event& update : updates) {
            if (update.timestamp <= snapshot.timestamp) {
                prior_updates.push_back(update);
            } else {
                break;  
            }
        }

        map<int, pair<string, int>> prior_state;
        for (const Event& update : prior_updates) {
            for (const DataItem& item : update.items) {
                prior_state[item.id] = {item.status, item.data};
            }
        }

        // Build snapshot state map 
        map<int, pair<string, int>> snapshot_state;
        for (const DataItem& item : snapshot.items) {
            snapshot_state[item.id] = {item.status, item.data};
        }

        if (!prior_state.empty()) {
            // S_ts must include every id in prior_state with exact same (status, data)
            for (const auto& [id, expected_value] : prior_state) {
                auto it = snapshot_state.find(id);
                if (it == snapshot_state.end()) {
                    cout << "ID " << id << " updated before S" << snapshot.timestamp 
                         << " but missing from snapshot" << endl;
                    return false;
                }
                if (it->second != expected_value) {
                    cout << "ID " << id << " value mismatch in S" << snapshot.timestamp 
                         << " expected (" << expected_value.first << "," << expected_value.second 
                         << ") got (" << it->second.first << "," << it->second.second << ")" << endl;
                    return false;
                }
            }
        }
    }
    
    return true;  
}


// Can not build a valid output string, if the last snapshot is less than the first update
// If the events are valid, then take the last snapshot, and apply the updates after the snapshot

optional<Event> find_base_snapshot(const EventStore& event_store) {
    const vector<Event>& snapshots = event_store.get_snapshots();
    const vector<Event>& updates = event_store.get_updates();
    
    if (snapshots.empty()) {
        return nullopt;  
    }
    
    int min_required_timestamp = 0;
    if (!updates.empty()) {
        min_required_timestamp = updates[0].timestamp;
    }
    
    // Find the acceptable snapshot with the maximum timestamp
    optional<Event> best_base = nullopt;
    for (const Event& snapshot : snapshots) {
        // Allow snapshot if timestamp >= first_update_timestamp - 1
        // This includes the original rule and the "one less" exception
        // If no updates, any snapshot is valid (min_required_timestamp is 0)
        bool is_valid_base;
        if (updates.empty()) {
            is_valid_base = true;  // Any snapshot is valid when no updates
        } else {
            is_valid_base = (snapshot.timestamp >= min_required_timestamp - 1);
        }
        
        if (is_valid_base) {
            if (!best_base.has_value() || snapshot.timestamp > best_base->timestamp) {
                best_base = snapshot;
            }
        }
    }
    
    if (!best_base.has_value()) {
        cout << "No valid base snapshot found, all snapshots are before first update U" 
             << min_required_timestamp << endl;
    }
    
    return best_base;
}

// Constructs the final state snapshot by applying updates to a valid base
// Only applies updates with timestamps in range (base.timestamp, T_latest]
// Returns empty string if no valid base snapshot exists
string build_final_state(const EventStore& event_store) {
    const vector<Event>& snapshots = event_store.get_snapshots();
    const vector<Event>& updates = event_store.get_updates();
    
    // Find a valid base snapshot
    auto base_opt = find_base_snapshot(event_store);
    if (!base_opt.has_value()) {
        return "";  
    }
    
    const Event& base = base_opt.value();
    
    // Determine T_latest (latest timestamp in the entire fragment)
    int T_latest = base.timestamp;
    
    // Find T_latest from snapshots
    if (!snapshots.empty()) {
        T_latest = max(T_latest, snapshots.back().timestamp);
    }
    
    // Find T_latest from updates
    if (!updates.empty()) {
        T_latest = max(T_latest, updates.back().timestamp);
    }
    
    // Initialize state from the base snapshot's items
    map<int, pair<string, int>> state;
    for (const DataItem& item : base.items) {
        state[item.id] = {item.status, item.data};
    }
    
    // Apply all updates with timestamps in (base.ts, T_latest]
    for (const Event& update : updates) {
        if (update.timestamp > base.timestamp && update.timestamp <= T_latest) {
            for (const DataItem& item : update.items) {
                state[item.id] = {item.status, item.data};  
            }
        }
    }
    
    // Emit the final snapshot at T_latest with items sorted by ascending id
    ostringstream result;
    result << "S" << T_latest;
    
    for (const auto& [id, value] : state) {
        result << "," << id << value.first << value.second;
    }
    
    return result.str();
}


// parses input, validates events, and builds final snapshot
string storage(string &input_str){
    
    // validate and parse input string before processing
    auto parsed_event_store = parse_events(input_str);
    if (!parsed_event_store.has_value()) {
        cout << "Failed to parse input, invalid format" << endl;
        return "";
    }
    EventStore &event_store = parsed_event_store.value();
    
    if(event_store.get_snapshots().empty() && event_store.get_updates().empty()){
        cout << "No events found in input" << endl;
        return "";
    } 

    // validate events according to consistency rules
    if (!validate_events(event_store)) {
        cout << "Event validation failed, inconsistent data" << endl;
        return "";
    }
    
    // build and return the final state
    string result = build_final_state(event_store);
    
    return result;
}


int main(){
    vector<string> test_cases = {
        "U50,1A0;S45;S55,1A0;U59,2A3",
        "U50,1A0;S45;S55,1A0;U58,1A1;U59,2A3",
        "U51,1A1;S45,1A0",
        "U50,2A1;S51,1A0;U52,1A1",
        "S50;U51,1A0",
        "S51;U51,1A0",
        "S51,1A0;U51,1A0",

        "S10,1A0;S12,1A1",
        "S10,1A0,2B0;S12,1A1",
        "S10;S12;S15",

        "U10,1A1;U12,2B2;S13,1A1,2B2",
        "U10,1A1;U12,2B2;S13,1A1,2B9",
        "U10,1A1;U12,2B2;S13,2B2",
        "U10,1A1;S12,1A1,99Z7;U20,1A3",

        "U10,1A1;S15,1A1",
        "U10,1A1;S15,1A9",
        "U10,1A1;U12,1A9;S15,1A9",

        "U10,1A0;S12,1A0;S13,1A0",
        "U10,1A0;S12,1A0;S13,1A1",

        "U51,1A0;S51,1A0",
        "U51,1A0;S51,1A1",
        "S51,1A0;U51,1A0",
        "S51,1A1;U51,1A0",

        "U10,1A1,2B2;S11,1A1,2B2;U20,2C3",
        "U10,1A1,2B2;U12,1C9;S15,1C9,2B2",
        "U10,1A1,2B2;U12,1C9;S15,1A1,2B2",

        "U50,1A0;S49,1A0",
        "S40;U50,1A0;S55,1A0;S54,1A0",
        "U30,1A0;U40,2B2;S25",

        "U10,1A1;S12,1A1,99Z7;U20,1A2",
        "U10,1A1;S12,1A9,99Z7",

        "U10,1A0;S12,1A0;S15,1A0",
        "U10,1A0;S12,1A0;S15,1A1",

        "U10,1A1;U12,2B2;S13,1A1,2B2;U14,1C3;S16,1C3,2B2;U20,3D4",
        "U10,1A1;U12,2B2;S13,1A1,2B2;S15,1A1,2B2;U18,2C7;S19,1A1,2C7",

        "U50",
        "S60,2A1,1A0",
        "X50,1A0",
        "S50,-1A0",
        "S50,1a0",
        "S50,1A",
        "U50,1AA0",
        "U50,1A0;U49,2A1",
        "S50;S49",

        "U0,1A0;S0,1A0",
        "S0;U0,1A0",

        "S10",
        "",
        "U10,1A0",
    };

    
    for (int i = 0; i < test_cases.size(); i++) {
        string input_str = test_cases[i];
        cout << "\nTest " << (i + 1) << endl;
        cout << "Input: " << input_str << endl;
        string output_str = storage(input_str);
        if (output_str.empty()) {
            cout << "Result: """ << endl;
        } else {
            cout << "Result: " << output_str << endl;
        }
    }
    
    return 0;
}

