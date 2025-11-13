#include "ContentBasedFilter.h"
#include <algorithm>
#include <map>
#include <iostream>

ContentBasedFilter::ContentBasedFilter(DatabaseManager* db) : RecommendationEngine(db) {}

std::string ContentBasedFilter::getEngineName() const {
    return "Content-Based Filter";
}

std::vector<std::string> ContentBasedFilter::findPreferredGenres(int userId) {
    std::vector<Rating> userRatings = dbManager->getUserRatings(userId);
    std::map<std::string, double> genreScores;
    
    // Calculate average rating per genre
    for (const auto& rating : userRatings) {
        if (rating.getRatingValue() >= 7.0) {  // Only consider highly rated movies
            Movie movie = dbManager->getMovieById(rating.getMovieId());
            genreScores[movie.getGenre()] += rating.getRatingValue();
        }
    }
    
    // Sort genres by preference
    std::vector<std::pair<std::string, double>> sortedGenres(genreScores.begin(), genreScores.end());
    std::sort(sortedGenres.begin(), sortedGenres.end(),
              [](const auto& a, const auto& b) { return a.second > b.second; });
    
    std::vector<std::string> preferredGenres;
    for (const auto& pair : sortedGenres) {
        preferredGenres.push_back(pair.first);
    }
    
    return preferredGenres;
}

std::vector<Movie> ContentBasedFilter::recommendMovies(int userId, int limit) {
    std::vector<Movie> recommendations;
    std::vector<std::string> preferredGenres = findPreferredGenres(userId);
    
    if (preferredGenres.empty()) {
        // If no preference, return top-rated movies overall
        std::cout << "No viewing history found. Showing popular movies..." << std::endl;
        std::vector<Movie> allMovies = dbManager->getAllMovies();
        std::sort(allMovies.begin(), allMovies.end(),
                  [](const Movie& a, const Movie& b) { return a.getRating() > b.getRating(); });
        
        for (size_t i = 0; i < std::min(static_cast<size_t>(limit), allMovies.size()); ++i) {
            recommendations.push_back(allMovies[i]);
        }
        return recommendations;
    }
    
    // Get user's watched movies
    std::vector<Rating> watchedRatings = dbManager->getUserRatings(userId);
    std::vector<int> watchedMovieIds;
    for (const auto& r : watchedRatings) {
        watchedMovieIds.push_back(r.getMovieId());
    }
    
    // Recommend movies from preferred genres
    for (const auto& genre : preferredGenres) {
        std::vector<Movie> genreMovies = dbManager->getTopMoviesByGenre(genre, 10);
        
        for (const auto& movie : genreMovies) {
            // Don't recommend already watched movies
            if (std::find(watchedMovieIds.begin(), watchedMovieIds.end(), movie.getMovieId()) 
                == watchedMovieIds.end()) {
                
                // Avoid duplicates
                bool alreadyAdded = false;
                for (const auto& rec : recommendations) {
                    if (rec.getMovieId() == movie.getMovieId()) {
                        alreadyAdded = true;
                        break;
                    }
                }
                
                if (!alreadyAdded) {
                    recommendations.push_back(movie);
                    if (recommendations.size() >= static_cast<size_t>(limit)) {
                        return recommendations;
                    }
                }
            }
        }
    }
    
    return recommendations;
}