#include "CollaborativeFilter.h"
#include <algorithm>
#include <cmath>
#include <iostream>

CollaborativeFilter::CollaborativeFilter(DatabaseManager* db) : RecommendationEngine(db) {}

std::string CollaborativeFilter::getEngineName() const {
    return "Collaborative Filter";
}

double CollaborativeFilter::calculateSimilarity(int userId1, int userId2) {
    std::vector<Rating> ratings1 = dbManager->getUserRatings(userId1);
    std::vector<Rating> ratings2 = dbManager->getUserRatings(userId2);
    
    // Create maps for easier lookup
    std::map<int, double> user1Ratings, user2Ratings;
    for (const auto& r : ratings1) {
        user1Ratings[r.getMovieId()] = r.getRatingValue();
    }
    for (const auto& r : ratings2) {
        user2Ratings[r.getMovieId()] = r.getRatingValue();
    }
    
    // Find common movies
    std::vector<int> commonMovies;
    for (const auto& pair : user1Ratings) {
        if (user2Ratings.find(pair.first) != user2Ratings.end()) {
            commonMovies.push_back(pair.first);
        }
    }
    
    if (commonMovies.empty()) {
        return 0.0;
    }
    
    // Calculate Pearson correlation
    double sum1 = 0, sum2 = 0, sum1Sq = 0, sum2Sq = 0, pSum = 0;
    int n = commonMovies.size();
    
    for (int movieId : commonMovies) {
        double rating1 = user1Ratings[movieId];
        double rating2 = user2Ratings[movieId];
        
        sum1 += rating1;
        sum2 += rating2;
        sum1Sq += rating1 * rating1;
        sum2Sq += rating2 * rating2;
        pSum += rating1 * rating2;
    }
    
    double num = pSum - (sum1 * sum2 / n);
    double den = sqrt((sum1Sq - sum1 * sum1 / n) * (sum2Sq - sum2 * sum2 / n));
    
    if (den == 0) {
        return 0.0;
    }
    
    return num / den;
}

std::vector<int> CollaborativeFilter::findSimilarUsers(int userId, int count) {
    std::vector<User> allUsers = dbManager->getAllUsers();
    std::vector<std::pair<int, double>> similarities;
    
    for (const auto& user : allUsers) {
        if (user.getUserId() != userId) {
            double similarity = calculateSimilarity(userId, user.getUserId());
            if (similarity > 0) {
                similarities.push_back({user.getUserId(), similarity});
            }
        }
    }
    
    // Sort by similarity (descending)
    std::sort(similarities.begin(), similarities.end(),
              [](const auto& a, const auto& b) { return a.second > b.second; });
    
    std::vector<int> similarUsers;
    for (size_t i = 0; i < std::min(static_cast<size_t>(count), similarities.size()); ++i) {
        similarUsers.push_back(similarities[i].first);
    }
    
    return similarUsers;
}

std::vector<Movie> CollaborativeFilter::recommendMovies(int userId, int limit) {
    std::vector<Movie> recommendations;
    std::vector<int> similarUsers = findSimilarUsers(userId, 5);
    
    if (similarUsers.empty()) {
        std::cout << "No similar users found. Showing popular movies..." << std::endl;
        std::vector<Movie> allMovies = dbManager->getAllMovies();
        std::sort(allMovies.begin(), allMovies.end(),
                  [](const Movie& a, const Movie& b) { return a.getRating() > b.getRating(); });
        
        for (size_t i = 0; i < std::min(static_cast<size_t>(limit), allMovies.size()); ++i) {
            recommendations.push_back(allMovies[i]);
        }
        return recommendations;
    }
    
    // Get current user's watched movies
    std::vector<Rating> watchedRatings = dbManager->getUserRatings(userId);
    std::vector<int> watchedMovieIds;
    for (const auto& r : watchedRatings) {
        watchedMovieIds.push_back(r.getMovieId());
    }
    
    // Collect movie recommendations from similar users
    std::map<int, double> movieScores;
    for (int similarUserId : similarUsers) {
        std::vector<Rating> similarUserRatings = dbManager->getUserRatings(similarUserId);
        double similarity = calculateSimilarity(userId, similarUserId);
        
        for (const auto& rating : similarUserRatings) {
            int movieId = rating.getMovieId();
            
            // Skip if already watched
            if (std::find(watchedMovieIds.begin(), watchedMovieIds.end(), movieId) 
                != watchedMovieIds.end()) {
                continue;
            }
            
            // Weight the rating by similarity
            movieScores[movieId] += rating.getRatingValue() * similarity;
        }
    }
    
    // Sort movies by score
    std::vector<std::pair<int, double>> sortedMovies(movieScores.begin(), movieScores.end());
    std::sort(sortedMovies.begin(), sortedMovies.end(),
              [](const auto& a, const auto& b) { return a.second > b.second; });
    
    // Get top recommendations
    for (size_t i = 0; i < std::min(static_cast<size_t>(limit), sortedMovies.size()); ++i) {
        Movie movie = dbManager->getMovieById(sortedMovies[i].first);
        recommendations.push_back(movie);
    }
    
    return recommendations;
}