#ifndef COLLABORATIVE_FILTER_H
#define COLLABORATIVE_FILTER_H

#include "RecommendationEngine.h"
#include <map>

// Collaborative filtering: recommends based on similar users' preferences
class CollaborativeFilter : public RecommendationEngine {
public:
    CollaborativeFilter(DatabaseManager* db);
    
    // Override pure virtual function
    std::vector<Movie> recommendMovies(int userId, int limit = 5) override;
    std::string getEngineName() const override;

private:
    // Helper methods
    std::vector<int> findSimilarUsers(int userId, int count = 3);
    double calculateSimilarity(int userId1, int userId2);
};

#endif // COLLABORATIVE_FILTER_H