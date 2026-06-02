#pragma once

namespace monosort {

// Field used to order icons when sorting a monitor.
enum class SortKey {
    Type, // Explorer "Type" text, then name (ascending)
    Name, // display name, natural order (ascending)
    Size, // file size, largest first, then name
    Date, // last-modified time, newest first, then name
};

} // namespace monosort
