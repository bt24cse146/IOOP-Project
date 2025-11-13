#ifndef SYSTEM_MANAGER_H
#define SYSTEM_MANAGER_H

#include "DatabaseManager.h"
#include "RecommendationEngine.h"
#include "ContentBasedFilter.h"
#include "CollaborativeFilter.h"
#include <memory>

// Main controller class demonstrating composition and polymorphism
class SystemManager {
private:
    DatabaseManager dbManager;
    std::unique_ptr<RecommendationEngine> recommendationEngine;
    int currentUserId;

    // Helper methods
    void displayMenu();
    void registerUser();
    void loginUser();
    void viewTopMoviesByGenre();
    void rateMovie();
    void viewRecommendations();
    void switchRecommendationEngine();
    void displayAllMovies();

public:
    SystemManager();
    ~SystemManager();

    void run();
    void initialize();
};

#endif // SYSTEM_MANAGER_H