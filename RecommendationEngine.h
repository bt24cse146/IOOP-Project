#ifndef RECOMMENDATION_ENGINE_H
#define RECOMMENDATION_ENGINE_H

#include <vector>
#include "Movie.h"
#include "DatabaseManager.h"

// Abstract base class demonstrating abstraction and polymorphism
class RecommendationEngine {
protected:
    DatabaseManager* dbManager;

public:
    RecommendationEngine(DatabaseManager* db) : dbManager(db) {}
    virtual ~RecommendationEngine() {}

    // Pure virtual function - must be implemented by derived classes
    virtual std::vector<Movie> recommendMovies(int userId, int limit = 5) = 0;
    
    // Common utility method
    virtual std::string getEngineName() const = 0;
};

#endif // RECOMMENDATION_ENGINE_H