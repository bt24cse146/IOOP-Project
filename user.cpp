#include "User.h"
#include <iostream>
#include <algorithm>

// Default constructor
User::User() : userId(0), name("") {}

// Parameterized constructor
User::User(int id, const std::string& name) : userId(id), name(name) {}

// Getters
int User::getUserId() const { return userId; }
std::string User::getName() const { return name; }
std::vector<int> User::getWatchedMovies() const { return watchedMovies; }

// Setters
void User::setUserId(int id) { userId = id; }
void User::setName(const std::string& n) { name = n; }

// Add a movie to watched list
void User::addWatchedMovie(int movieId) {
    if (!hasWatchedMovie(movieId)) {
        watchedMovies.push_back(movieId);
    }
}

// Display user information
void User::displayInfo() const {
    std::cout << "User ID: " << userId << " | Name: " << name << std::endl;
    std::cout << "Watched Movies: " << watchedMovies.size() << std::endl;
}

// Check if user has watched a movie
bool User::hasWatchedMovie(int movieId) const {
    return std::find(watchedMovies.begin(), watchedMovies.end(), movieId) != watchedMovies.end();
}