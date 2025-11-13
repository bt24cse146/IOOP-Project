#ifndef CONTENT_BASED_FILTER_H
#define CONTENT_BASED_FILTER_H

#include "RecommendationEngine.h"
#include <map>

// Content-based filtering: recommends movies based on genres user liked
class ContentBasedFilter : public RecommendationEngine {
public:
    ContentBasedFilter(DatabaseManager* db);
    
    // Override pure virtual function
    std::vector<Movie> recommendMovies(int userId, int limit = 5) override;
    std::string getEngineName() const override;

private:
    // Helper method to find preferred genres
    std::vector<std::string> findPreferredGenres(int userId);
};

#endif // CONTENT_BASED_FILTER_H