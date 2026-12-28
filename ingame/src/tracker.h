#pragma once
#include <string>
#include "events.h"
struct TrackerView { bool valid=false; int total=0, positive=0, negative=0, count=0; std::vector<Record> records; std::string chapter, status="Waiting for tracker", change; };
void tracker_run();
TrackerView tracker_view();
