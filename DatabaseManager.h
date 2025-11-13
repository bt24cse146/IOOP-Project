#ifndef DATABASE_MANAGER_H
#define DATABASE_MANAGER_H

#include <sqlite3.h>
#include <string>
#include <vector>
#include <map> // NEW: Added for filter map
#include "Movie.h"
#include "User.h"
#include "Rating.h"

class DatabaseManager {
private:
    sqlite3* db;
    std::string dbPath;

    // Helper method to execute SQL
    bool executeSQL(const std::string& sql);

    // NEW: Helper function to build Movie from SQL statement
    Movie buildMovieFromStatement(sqlite3_stmt* stmt);

public:
    // Constructor and Destructor
    DatabaseManager(const std::string& dbPath = "movies.db");
    ~DatabaseManager();

    // Connection methods
    bool connect();
    void disconnect();

    // Table creation
    bool createTables();

    // Movie operations
    bool insertMovie(const Movie& movie); // UPDATED: Will now use prepared statements
    std::vector<Movie> getAllMovies();
    std::vector<Movie> getTopMoviesByGenre(const std::string& genre, int limit = 5);
    Movie getMovieById(int movieId);
    // NEW: Function to get movies based on filters
    std::vector<Movie> getFilteredMovies(const std::map<std::string, std::string>& filters);
    // NEW: Function to search movies by title
    std::vector<Movie> searchMoviesByTitle(const std::string& titleQuery);

    // User operations
    bool insertUser(const User& user);
    User getUserById(int userId);
    std::vector<User> getAllUsers();

    // Rating operations
    bool insertRating(int userId, int movieId, double ratingValue);
    std::vector<Rating> getUserRatings(int userId);
    std::vector<Rating> getAllRatings();
    double getAverageRating(int movieId);

    // Utility
    void populateSampleData(); // UPDATED: Will add new data
    int getLastInsertId();
};

#endif // DATABASE_MANAGER_H