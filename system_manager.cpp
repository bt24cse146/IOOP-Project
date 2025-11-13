#include "SystemManager.h"
#include <iostream>
#include <limits>

SystemManager::SystemManager() : currentUserId(0) {
    // Default to Content-Based Filter
    recommendationEngine = std::make_unique<ContentBasedFilter>(&dbManager);
}

SystemManager::~SystemManager() {}

void SystemManager::initialize() {
    std::cout << "\n=== Movie Recommendation System ===" << std::endl;
    std::cout << "Initializing database..." << std::endl;
    
    if (!dbManager.connect()) {
        std::cerr << "Failed to connect to database!" << std::endl;
        return;
    }
    
    if (!dbManager.createTables()) {
        std::cerr << "Failed to create tables!" << std::endl;
        return;
    }
    
    // Check if database is empty
    std::vector<Movie> movies = dbManager.getAllMovies();
    if (movies.empty()) {
        std::cout << "Populating sample data..." << std::endl;
        dbManager.populateSampleData();
    }
    
    std::cout << "System initialized successfully!" << std::endl;
}

void SystemManager::displayMenu() {
    std::cout << "\n======================================" << std::endl;
    std::cout << "    MOVIE RECOMMENDATION SYSTEM" << std::endl;
    std::cout << "======================================" << std::endl;
    std::cout << "Current Recommendation Engine: " << recommendationEngine->getEngineName() << std::endl;
    if (currentUserId > 0) {
        User user = dbManager.getUserById(currentUserId);
        std::cout << "Logged in as: " << user.getName() << " (ID: " << currentUserId << ")" << std::endl;
    }
    std::cout << "======================================" << std::endl;
    std::cout << "1. Register New User" << std::endl;
    std::cout << "2. Login" << std::endl;
    std::cout << "3. View All Movies" << std::endl;
    std::cout << "4. View Top Movies by Genre" << std::endl;
    std::cout << "5. Rate a Movie" << std::endl;
    std::cout << "6. Get Movie Recommendations" << std::endl;
    std::cout << "7. Switch Recommendation Engine" << std::endl;
    std::cout << "8. Exit" << std::endl;
    std::cout << "======================================" << std::endl;
    std::cout << "Enter your choice: ";
}

void SystemManager::registerUser() {
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    std::string name;
    std::cout << "\nEnter your name: ";
    std::getline(std::cin, name);
    
    User newUser(0, name);
    if (dbManager.insertUser(newUser)) {
        currentUserId = dbManager.getLastInsertId();
        std::cout << "User registered successfully! Your User ID is: " << currentUserId << std::endl;
    } else {
        std::cout << "Failed to register user." << std::endl;
    }
}

void SystemManager::loginUser() {
    int userId;
    std::cout << "\nEnter your User ID: ";
    std::cin >> userId;
    
    User user = dbManager.getUserById(userId);
    if (user.getUserId() > 0) {
        currentUserId = userId;
        std::cout << "Welcome back, " << user.getName() << "!" << std::endl;
    } else {
        std::cout << "User not found. Please register first." << std::endl;
    }
}

void SystemManager::displayAllMovies() {
    std::cout << "\n=== All Available Movies ===" << std::endl;
    std::vector<Movie> movies = dbManager.getAllMovies();
    
    if (movies.empty()) {
        std::cout << "No movies available." << std::endl;
        return;
    }
    
    for (const auto& movie : movies) {
        movie.displayInfo();
    }
}

void SystemManager::viewTopMoviesByGenre() {
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    std::string genre;
    std::cout << "\nAvailable Genres: Action, Drama, Sci-Fi, Animation, Horror" << std::endl;
    std::cout << "Enter genre: ";
    std::getline(std::cin, genre);
    
    std::vector<Movie> topMovies = dbManager.getTopMoviesByGenre(genre, 5);
    
    if (topMovies.empty()) {
        std::cout << "No movies found in this genre." << std::endl;
        return;
    }
    
    std::cout << "\n=== Top 5 " << genre << " Movies ===" << std::endl;
    for (const auto& movie : topMovies) {
        movie.displayInfo();
    }
}

void SystemManager::rateMovie() {
    if (currentUserId == 0) {
        std::cout << "\nPlease login first!" << std::endl;
        return;
    }
    
    int movieId;
    double rating;
    
    std::cout << "\nEnter Movie ID to rate: ";
    std::cin >> movieId;
    
    Movie movie = dbManager.getMovieById(movieId);
    if (movie.getMovieId() == 0) {
        std::cout << "Movie not found!" << std::endl;
        return;
    }
    
    std::cout << "Rating movie: " << movie.getTitle() << std::endl;
    std::cout << "Enter your rating (0-10): ";
    std::cin >> rating;
    
    if (rating < 0 || rating > 10) {
        std::cout << "Invalid rating! Please enter a value between 0 and 10." << std::endl;
        return;
    }
    
    if (dbManager.insertRating(currentUserId, movieId, rating)) {
        std::cout << "Rating submitted successfully!" << std::endl;
    } else {
        std::cout << "Failed to submit rating." << std::endl;
    }
}

void SystemManager::viewRecommendations() {
    if (currentUserId == 0) {
        std::cout << "\nPlease login first!" << std::endl;
        return;
    }
    
    std::cout << "\n=== Generating Recommendations using " 
              << recommendationEngine->getEngineName() << " ===" << std::endl;
    
    // Polymorphic call - the actual implementation depends on the engine type
    std::vector<Movie> recommendations = recommendationEngine->recommendMovies(currentUserId, 5);
    
    if (recommendations.empty()) {
        std::cout << "No recommendations available at this time." << std::endl;
        return;
    }
    
    std::cout << "\nRecommended Movies for You:" << std::endl;
    for (size_t i = 0; i < recommendations.size(); ++i) {
        std::cout << (i + 1) << ". ";
        recommendations[i].displayInfo();
    }
}

void SystemManager::switchRecommendationEngine() {
    std::cout << "\n=== Switch Recommendation Engine ===" << std::endl;
    std::cout << "1. Content-Based Filter" << std::endl;
    std::cout << "2. Collaborative Filter" << std::endl;
    std::cout << "Enter your choice: ";
    
    int choice;
    std::cin >> choice;
    
    // Demonstrating polymorphism - dynamic engine selection
    if (choice == 1) {
        recommendationEngine = std::make_unique<ContentBasedFilter>(&dbManager);
        std::cout << "Switched to Content-Based Filter" << std::endl;
    } else if (choice == 2) {
        recommendationEngine = std::make_unique<CollaborativeFilter>(&dbManager);
        std::cout << "Switched to Collaborative Filter" << std::endl;
    } else {
        std::cout << "Invalid choice!" << std::endl;
    }
}

void SystemManager::run() {
    initialize();
    
    int choice;
    bool running = true;
    
    while (running) {
        displayMenu();
        std::cin >> choice;
        
        if (std::cin.fail()) {
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            std::cout << "Invalid input! Please enter a number." << std::endl;
            continue;
        }
        
        switch (choice) {
            case 1:
                registerUser();
                break;
            case 2:
                loginUser();
                break;
            case 3:
                displayAllMovies();
                break;
            case 4:
                viewTopMoviesByGenre();
                break;
            case 5:
                rateMovie();
                break;
            case 6:
                viewRecommendations();
                break;
            case 7:
                switchRecommendationEngine();
                break;
            case 8:
                std::cout << "\nThank you for using the Movie Recommendation System!" << std::endl;
                running = false;
                break;
            default:
                std::cout << "Invalid choice! Please try again." << std::endl;
        }
    }
}