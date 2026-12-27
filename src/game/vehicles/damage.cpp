// damage.hpp defines shared vehicle damage data. The existing Truck in
// range/vehicle.hpp applies hits and transfers attached parts together.
// range/vehicle.cpp consumes those results when rebuilding Jolt bodies.
// Keep a single simulation owner during the M08 migration.
