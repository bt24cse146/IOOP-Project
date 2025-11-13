#include "DatabaseManager.h"
#include <iostream>
#include <sstream> // NEW: For building filter queries
#include <map>     // NEW: For filter map

DatabaseManager::DatabaseManager(const std::string &path) : db(nullptr), dbPath(path) {}

DatabaseManager::~DatabaseManager()
{
    disconnect();
}

bool DatabaseManager::connect()
{
    int rc = sqlite3_open(dbPath.c_str(), &db);
    if (rc != SQLITE_OK)
    {
        std::cerr << "Cannot open database: " << sqlite3_errmsg(db) << std::endl;
        return false;
    }
    std::cout << "Database connected successfully!" << std::endl;
    return true;
}

void DatabaseManager::disconnect()
{
    if (db)
    {
        sqlite3_close(db);
        db = nullptr;
    }
}

bool DatabaseManager::executeSQL(const std::string &sql)
{
    char *errMsg = nullptr;
    int rc = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK)
    {
        std::cerr << "SQL error: " << errMsg << std::endl;
        sqlite3_free(errMsg);
        return false;
    }
    return true;
}

// NEW: Helper function to build a Movie object from a query result
Movie DatabaseManager::buildMovieFromStatement(sqlite3_stmt *stmt)
{
    int id = sqlite3_column_int(stmt, 0);
    std::string title = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1));
    std::string genre = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 2));
    int year = sqlite3_column_int(stmt, 3);
    std::string lang = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 4));
    std::string region = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 5));
    double rating = sqlite3_column_double(stmt, 6);
    return Movie(id, title, genre, year, lang, region, rating);
}

bool DatabaseManager::createTables()
{
    // UPDATED: Added new columns to the movies table
    std::string moviesTable = R"(
        CREATE TABLE IF NOT EXISTS movies (
            movie_id INTEGER PRIMARY KEY AUTOINCREMENT,
            title TEXT NOT NULL,
            genre TEXT NOT NULL,
            release_year INTEGER,
            language TEXT,
            region TEXT,
            avg_rating REAL DEFAULT 0.0
        );
    )";

    std::string usersTable = R"(
        CREATE TABLE IF NOT EXISTS users (
            user_id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL
        );
    )";

    std::string ratingsTable = R"(
        CREATE TABLE IF NOT EXISTS ratings (
            rating_id INTEGER PRIMARY KEY AUTOINCREMENT,
            user_id INTEGER,
            movie_id INTEGER,
            rating REAL,
            FOREIGN KEY(user_id) REFERENCES users(user_id),
            FOREIGN KEY(movie_id) REFERENCES movies(movie_id)
        );
    )";

    return executeSQL(moviesTable) && executeSQL(usersTable) && executeSQL(ratingsTable);
}

// UPDATED: Switched to prepared statements to prevent SQL injection (much safer!)
bool DatabaseManager::insertMovie(const Movie &movie)
{
    std::string sql = "INSERT INTO movies (title, genre, release_year, language, region, avg_rating) VALUES (?, ?, ?, ?, ?, ?);";

    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
    {
        std::cerr << "SQL error (prepare): " << sqlite3_errmsg(db) << std::endl;
        return false;
    }

    // Bind values to the statement
    sqlite3_bind_text(stmt, 1, movie.getTitle().c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, movie.getGenre().c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 3, movie.getReleaseYear());
    sqlite3_bind_text(stmt, 4, movie.getLanguage().c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 5, movie.getRegion().c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_double(stmt, 6, movie.getRating());

    bool success = false;
    if (sqlite3_step(stmt) == SQLITE_DONE)
    {
        success = true;
    }
    else
    {
        std::cerr << "SQL error (step): " << sqlite3_errmsg(db) << std::endl;
    }

    sqlite3_finalize(stmt);
    return success;
}

std::vector<Movie> DatabaseManager::getAllMovies()
{
    std::vector<Movie> movies;
    // UPDATED: Select all new columns
    std::string sql = "SELECT movie_id, title, genre, release_year, language, region, avg_rating FROM movies;";

    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK)
    {
        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            // UPDATED: Use new helper function
            movies.push_back(buildMovieFromStatement(stmt));
        }
    }
    sqlite3_finalize(stmt);
    return movies;
}

std::vector<Movie> DatabaseManager::getTopMoviesByGenre(const std::string &genre, int limit)
{
    std::vector<Movie> movies;
    // UPDATED: Select all new columns
    std::string sql = "SELECT movie_id, title, genre, release_year, language, region, avg_rating FROM movies WHERE genre=?"
                      " ORDER BY avg_rating DESC LIMIT ?;";

    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK)
    {
        // UPDATED: Bind parameters for safety
        sqlite3_bind_text(stmt, 1, genre.c_str(), -1, SQLITE_STATIC);
        sqlite3_bind_int(stmt, 2, limit);

        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            // UPDATED: Use new helper function
            movies.push_back(buildMovieFromStatement(stmt));
        }
    }
    sqlite3_finalize(stmt);
    return movies;
}

Movie DatabaseManager::getMovieById(int movieId)
{
    // UPDATED: Select all new columns
    std::string sql = "SELECT movie_id, title, genre, release_year, language, region, avg_rating FROM movies WHERE movie_id=?;";

    sqlite3_stmt *stmt;
    Movie movie;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK)
    {
        // UPDATED: Bind parameter
        sqlite3_bind_int(stmt, 1, movieId);

        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            // UPDATED: Use new helper function
            movie = buildMovieFromStatement(stmt);
        }
    }
    sqlite3_finalize(stmt);
    return movie;
}

// NEW: Implementation for the dynamic filter function
std::vector<Movie> DatabaseManager::getFilteredMovies(const std::map<std::string, std::string> &filters)
{
    std::vector<Movie> movies;
    std::stringstream sql_ss;
    sql_ss << "SELECT movie_id, title, genre, release_year, language, region, avg_rating FROM movies WHERE 1=1";

    std::vector<std::string> values;

    if (filters.count("release_year") && !filters.at("release_year").empty())
    {
        sql_ss << " AND release_year = ?";
        values.push_back(filters.at("release_year"));
    }
    if (filters.count("language") && !filters.at("language").empty())
    {
        sql_ss << " AND language LIKE ?";
        values.push_back("%" + filters.at("language") + "%");
    }
    if (filters.count("region") && !filters.at("region").empty())
    {
        sql_ss << " AND region LIKE ?";
        values.push_back("%" + filters.at("region") + "%");
    }

    sql_ss << " ORDER BY avg_rating DESC;";

    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql_ss.str().c_str(), -1, &stmt, nullptr) == SQLITE_OK)
    {
        // Bind all the values
        for (size_t i = 0; i < values.size(); ++i)
        {
            sqlite3_bind_text(stmt, i + 1, values[i].c_str(), -1, SQLITE_TRANSIENT);
        }

        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            movies.push_back(buildMovieFromStatement(stmt));
        }
    }
    else
    {
        std::cerr << "SQL error (prepare filtered): " << sqlite3_errmsg(db) << std::endl;
    }
    sqlite3_finalize(stmt);
    return movies;
}

// NEW: Implementation for the title search function
std::vector<Movie> DatabaseManager::searchMoviesByTitle(const std::string &titleQuery)
{
    std::vector<Movie> movies;
    std::string sql = "SELECT movie_id, title, genre, release_year, language, region, avg_rating "
                      "FROM movies WHERE title LIKE ? ORDER BY avg_rating DESC;";

    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK)
    {
        std::string query = "%" + titleQuery + "%";
        sqlite3_bind_text(stmt, 1, query.c_str(), -1, SQLITE_TRANSIENT);

        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            movies.push_back(buildMovieFromStatement(stmt));
        }
    }
    else
    {
        std::cerr << "SQL error (prepare search): " << sqlite3_errmsg(db) << std::endl;
    }
    sqlite3_finalize(stmt);
    return movies;
}

bool DatabaseManager::insertUser(const User &user)
{
    // UPDATED: Switched to prepared statements
    std::string sql = "INSERT INTO users (name) VALUES (?);";
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
    {
        std::cerr << "SQL error (prepare): " << sqlite3_errmsg(db) << std::endl;
        return false;
    }
    sqlite3_bind_text(stmt, 1, user.getName().c_str(), -1, SQLITE_STATIC);
    bool success = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);
    return success;
}

User DatabaseManager::getUserById(int userId)
{
    std::string sql = "SELECT user_id, name FROM users WHERE user_id=?;";

    sqlite3_stmt *stmt;
    User user;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK)
    {
        sqlite3_bind_int(stmt, 1, userId);
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            int id = sqlite3_column_int(stmt, 0);
            std::string name = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1));
            user = User(id, name);
        }
    }
    sqlite3_finalize(stmt);
    return user;
}

std::vector<User> DatabaseManager::getAllUsers()
{
    std::vector<User> users;
    std::string sql = "SELECT user_id, name FROM users;";

    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK)
    {
        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            int id = sqlite3_column_int(stmt, 0);
            std::string name = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1));
            users.push_back(User(id, name));
        }
    }
    sqlite3_finalize(stmt);
    return users;
}

bool DatabaseManager::insertRating(int userId, int movieId, double ratingValue)
{
    // UPDATED: Switched to prepared statements
    std::string sql = "INSERT INTO ratings (user_id, movie_id, rating) VALUES (?, ?, ?);";

    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
    {
        std::cerr << "SQL error (prepare): " << sqlite3_errmsg(db) << std::endl;
        return false;
    }

    sqlite3_bind_int(stmt, 1, userId);
    sqlite3_bind_int(stmt, 2, movieId);
    sqlite3_bind_double(stmt, 3, ratingValue);

    if (sqlite3_step(stmt) != SQLITE_DONE)
    {
        std::cerr << "SQL error (step): " << sqlite3_errmsg(db) << std::endl;
        sqlite3_finalize(stmt);
        return false;
    }
    sqlite3_finalize(stmt);

    // Update average rating for the movie
    std::string updateSql = "UPDATE movies SET avg_rating = "
                            "(SELECT AVG(rating) FROM ratings WHERE movie_id=?) "
                            "WHERE movie_id=?;";

    if (sqlite3_prepare_v2(db, updateSql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
    {
        std::cerr << "SQL error (prepare update): " << sqlite3_errmsg(db) << std::endl;
        return false;
    }
    sqlite3_bind_int(stmt, 1, movieId);
    sqlite3_bind_int(stmt, 2, movieId);

    bool success = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);
    return success;
}

std::vector<Rating> DatabaseManager::getUserRatings(int userId)
{
    std::vector<Rating> ratings;
    std::string sql = "SELECT user_id, movie_id, rating FROM ratings WHERE user_id=?;";

    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK)
    {
        sqlite3_bind_int(stmt, 1, userId);
        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            int uid = sqlite3_column_int(stmt, 0);
            int mid = sqlite3_column_int(stmt, 1);
            double rating = sqlite3_column_double(stmt, 2);
            ratings.push_back(Rating(uid, mid, rating));
        }
    }
    sqlite3_finalize(stmt);
    return ratings;
}

// ... (getAllRatings and getAverageRating are fine, but could be made safer too)
// For brevity, I'll leave them as-is, but they could be updated like the others.

std::vector<Rating> DatabaseManager::getAllRatings()
{
    // This function is fine as-is for now
    std::vector<Rating> ratings;
    std::string sql = "SELECT user_id, movie_id, rating FROM ratings;";

    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK)
    {
        while (sqlite3_step(stmt) == SQLITE_ROW)
        {
            int uid = sqlite3_column_int(stmt, 0);
            int mid = sqlite3_column_int(stmt, 1);
            double rating = sqlite3_column_double(stmt, 2);
            ratings.push_back(Rating(uid, mid, rating));
        }
    }
    sqlite3_finalize(stmt);
    return ratings;
}

double DatabaseManager::getAverageRating(int movieId)
{
    // This function is fine as-is for now
    std::string sql = "SELECT AVG(rating) FROM ratings WHERE movie_id=" +
                      std::to_string(movieId) + ";";

    sqlite3_stmt *stmt;
    double avgRating = 0.0;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK)
    {
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            avgRating = sqlite3_column_double(stmt, 0);
        }
    }
    sqlite3_finalize(stmt);
    return avgRating;
}

// UPDATED: Populate sample data with all the new fields
void DatabaseManager::populateSampleData()
{
    // insertMovie(Movie(0, "The Dark Knight", "Action", 2008, "English", "USA/UK", 9.0));
    // insertMovie(Movie(0, "Inception", "Action", 2010, "English", "USA/UK", 8.8));
    // insertMovie(Movie(0, "The Godfather", "Drama", 1972, "English", "USA", 9.2));
    // insertMovie(Movie(0, "Pulp Fiction", "Drama", 1994, "English", "USA", 8.9));
    // insertMovie(Movie(0, "The Shawshank Redemption", "Drama", 1994, "English", "USA", 9.3));
    // insertMovie(Movie(0, "Forrest Gump", "Drama", 1994, "English", "USA", 8.8));
    // insertMovie(Movie(0, "The Matrix", "Sci-Fi", 1999, "English", "USA", 8.7));
    // insertMovie(Movie(0, "Interstellar", "Sci-Fi", 2014, "English", "USA/UK", 8.6));
    // insertMovie(Movie(0, "The Avengers", "Action", 2012, "English", "USA", 8.0));
    // insertMovie(Movie(0, "Gladiator", "Action", 2000, "English", "USA/UK", 8.5));
    // insertMovie(Movie(0, "The Lion King", "Animation", 1994, "English", "USA", 8.5));
    // insertMovie(Movie(0, "Toy Story", "Animation", 1995, "English", "USA", 8.3));
    // insertMovie(Movie(0, "Spirited Away", "Animation", 2001, "Japanese", "Japan", 8.6));
    // insertMovie(Movie(0, "Parasite", "Thriller", 2019, "Korean", "South Korea", 8.6));
    // insertMovie(Movie(0, "Amelie", "Romance", 2001, "French", "France", 8.3));

    insertMovie(Movie(0, "The Lion King", "Animation", 1994, "English", "USA", 8.5));
    insertMovie(Movie(0, "Toy Story", "Animation", 1995, "English", "USA", 8.3));
    insertMovie(Movie(0, "Spirited Away", "Animation", 2001, "Japanese", "Japan", 8.6));
    insertMovie(Movie(0, "Parasite", "Thriller", 2019, "Korean", "South Korea", 8.6));
    insertMovie(Movie(0, "Amelie", "Romance", 2001, "French", "France", 8.3));
    insertMovie(Movie(0, "The Godfather", "Crime", 1972, "English", "USA", 9.2));
    insertMovie(Movie(0, "The Shawshank Redemption", "Drama", 1994, "English", "USA", 9.3));
    insertMovie(Movie(0, "Pulp Fiction", "Crime", 1994, "English", "USA", 8.9));
    insertMovie(Movie(0, "Inception", "Sci-Fi", 2010, "English", "USA", 8.8));
    insertMovie(Movie(0, "The Dark Knight", "Action", 2008, "English", "USA", 9.0));
    insertMovie(Movie(0, "Forrest Gump", "Drama", 1994, "English", "USA", 8.8));
    insertMovie(Movie(0, "The Matrix", "Sci-Fi", 1999, "English", "USA", 8.7));
    insertMovie(Movie(0, "Interstellar", "Sci-Fi", 2014, "English", "USA", 8.6));
    insertMovie(Movie(0, "City of God", "Crime", 2002, "Portuguese", "Brazil", 8.6));
    insertMovie(Movie(0, "Seven Samurai", "Drama", 1954, "Japanese", "Japan", 8.6));
    insertMovie(Movie(0, "Fight Club", "Drama", 1999, "English", "USA", 8.8));
    insertMovie(Movie(0, "The Lord of the Rings: The Fellowship of the Ring", "Fantasy", 2001, "English", "New Zealand", 8.8));
    insertMovie(Movie(0, "The Lord of the Rings: The Two Towers", "Fantasy", 2002, "English", "New Zealand", 8.7));
    insertMovie(Movie(0, "The Lord of the Rings: The Return of the King", "Fantasy", 2003, "English", "New Zealand", 8.9));
    insertMovie(Movie(0, "Schindler's List", "History", 1993, "English", "USA", 8.9));
    insertMovie(Movie(0, "The Prestige", "Drama", 2006, "English", "USA", 8.5));
    insertMovie(Movie(0, "Gladiator", "Action", 2000, "English", "USA", 8.5));
    insertMovie(Movie(0, "The Departed", "Crime", 2006, "English", "USA", 8.5));
    insertMovie(Movie(0, "Whiplash", "Drama", 2014, "English", "USA", 8.5));
    insertMovie(Movie(0, "The Intouchables", "Comedy", 2011, "French", "France", 8.5));
    insertMovie(Movie(0, "Oldboy", "Thriller", 2003, "Korean", "South Korea", 8.4));
    insertMovie(Movie(0, "The Green Mile", "Drama", 1999, "English", "USA", 8.6));
    insertMovie(Movie(0, "The Silence of the Lambs", "Thriller", 1991, "English", "USA", 8.6));
    insertMovie(Movie(0, "The Usual Suspects", "Crime", 1995, "English", "USA", 8.5));
    insertMovie(Movie(0, "Saving Private Ryan", "War", 1998, "English", "USA", 8.6));
    insertMovie(Movie(0, "The Pianist", "Drama", 2002, "English", "France", 8.5));
    insertMovie(Movie(0, "The Lion", "Drama", 2016, "English", "Australia", 7.6));
    insertMovie(Movie(0, "Casablanca", "Romance", 1942, "English", "USA", 8.5));
    insertMovie(Movie(0, "Rear Window", "Mystery", 1954, "English", "USA", 8.5));
    insertMovie(Movie(0, "Vertigo", "Mystery", 1958, "English", "USA", 8.3));
    insertMovie(Movie(0, "Psycho", "Horror", 1960, "English", "USA", 8.5));
    insertMovie(Movie(0, "The Shining", "Horror", 1980, "English", "USA", 8.4));
    insertMovie(Movie(0, "Blade Runner", "Sci-Fi", 1982, "English", "USA", 8.1));
    insertMovie(Movie(0, "Blade Runner 2049", "Sci-Fi", 2017, "English", "USA", 8.0));
    insertMovie(Movie(0, "Back to the Future", "Adventure", 1985, "English", "USA", 8.5));
    insertMovie(Movie(0, "The Social Network", "Drama", 2010, "English", "USA", 7.7));
    insertMovie(Movie(0, "La La Land", "Musical", 2016, "English", "USA", 8.0));
    insertMovie(Movie(0, "The Grand Budapest Hotel", "Comedy", 2014, "English", "USA", 8.1));
    insertMovie(Movie(0, "Moonlight", "Drama", 2016, "English", "USA", 7.4));
    insertMovie(Movie(0, "Mad Max: Fury Road", "Action", 2015, "English", "Australia", 8.1));
    insertMovie(Movie(0, "The Terminator", "Sci-Fi", 1984, "English", "USA", 8.0));
    insertMovie(Movie(0, "Terminator 2: Judgment Day", "Sci-Fi", 1991, "English", "USA", 8.5));
    insertMovie(Movie(0, "Coco", "Animation", 2017, "English", "USA", 8.4));
    insertMovie(Movie(0, "Up", "Animation", 2009, "English", "USA", 8.2));
    insertMovie(Movie(0, "WALL-E", "Animation", 2008, "English", "USA", 8.4));
    insertMovie(Movie(0, "Finding Nemo", "Animation", 2003, "English", "USA", 8.1));
    insertMovie(Movie(0, "Ratatouille", "Animation", 2007, "English", "USA", 8.0));
    insertMovie(Movie(0, "Inside Out", "Animation", 2015, "English", "USA", 8.1));
    insertMovie(Movie(0, "The Incredibles", "Animation", 2004, "English", "USA", 8.0));
    insertMovie(Movie(0, "Django Unchained", "Western", 2012, "English", "USA", 8.4));
    insertMovie(Movie(0, "The Hateful Eight", "Western", 2015, "English", "USA", 7.8));
    insertMovie(Movie(0, "Once Upon a Time in Hollywood", "Comedy", 2019, "English", "USA", 7.6));
    insertMovie(Movie(0, "Joker", "Drama", 2019, "English", "USA", 8.4));
    insertMovie(Movie(0, "Whale Rider", "Drama", 2002, "English", "New Zealand", 7.5));
    insertMovie(Movie(0, "My Neighbor Totoro", "Animation", 1988, "Japanese", "Japan", 8.2));
    insertMovie(Movie(0, "Grave of the Fireflies", "Animation", 1988, "Japanese", "Japan", 8.5));
    insertMovie(Movie(0, "Kiki's Delivery Service", "Animation", 1989, "Japanese", "Japan", 7.9));
    insertMovie(Movie(0, "The Seventh Seal", "Drama", 1957, "Swedish", "Sweden", 8.2));
    insertMovie(Movie(0, "Cinema Paradiso", "Drama", 1988, "Italian", "Italy", 8.5));
    insertMovie(Movie(0, "Life Is Beautiful", "Comedy", 1997, "Italian", "Italy", 8.6));
    insertMovie(Movie(0, "The Bicycle Thief", "Drama", 1948, "Italian", "Italy", 8.3));
    insertMovie(Movie(0, "Roma", "Drama", 2018, "Spanish", "Mexico", 7.7));
    insertMovie(Movie(0, "Yojimbo", "Action", 1961, "Japanese", "Japan", 8.2));
    insertMovie(Movie(0, "Rashomon", "Drama", 1950, "Japanese", "Japan", 8.2));
    insertMovie(Movie(0, "A Separation", "Drama", 2011, "Persian", "Iran", 8.3));
    insertMovie(Movie(0, "The Salesman", "Drama", 2016, "Persian", "Iran", 7.7));
    insertMovie(Movie(0, "Pan's Labyrinth", "Fantasy", 2006, "Spanish", "Spain", 8.2));
    insertMovie(Movie(0, "All About Eve", "Drama", 1950, "English", "USA", 8.2));
    insertMovie(Movie(0, "The Truman Show", "Drama", 1998, "English", "USA", 8.1));
    insertMovie(Movie(0, "Memento", "Mystery", 2000, "English", "USA", 8.4));
    insertMovie(Movie(0, "American Beauty", "Drama", 1999, "English", "USA", 8.3));
    insertMovie(Movie(0, "No Country for Old Men", "Crime", 2007, "English", "USA", 8.1));
    insertMovie(Movie(0, "There Will Be Blood", "Drama", 2007, "English", "USA", 8.2));
    insertMovie(Movie(0, "Fargo", "Crime", 1996, "English", "USA", 8.1));
    insertMovie(Movie(0, "The Big Lebowski", "Comedy", 1998, "English", "USA", 8.1));
    insertMovie(Movie(0, "Trainspotting", "Drama", 1996, "English", "UK", 8.1));
    insertMovie(Movie(0, "Slumdog Millionaire", "Drama", 2008, "English", "UK", 8.0));
    insertMovie(Movie(0, "The Lives of Others", "Drama", 2006, "German", "Germany", 8.4));
    insertMovie(Movie(0, "Downfall", "Biography", 2004, "German", "Germany", 8.2));
    insertMovie(Movie(0, "Goodfellas", "Crime", 1990, "English", "USA", 8.7));
    insertMovie(Movie(0, "The Sixth Sense", "Thriller", 1999, "English", "USA", 8.1));
    insertMovie(Movie(0, "Amadeus", "Biography", 1984, "English", "USA", 8.3));
    insertMovie(Movie(0, "Twelve Angry Men", "Drama", 1957, "English", "USA", 8.9));
    insertMovie(Movie(0, "The Apartment", "Comedy", 1960, "English", "USA", 8.3));
    insertMovie(Movie(0, "Chinatown", "Mystery", 1974, "English", "USA", 8.2));
    insertMovie(Movie(0, "The Great Dictator", "Comedy", 1940, "English", "USA", 8.5));
    insertMovie(Movie(0, "Metropolis", "Sci-Fi", 1927, "German", "Germany", 8.3));
    insertMovie(Movie(0, "Dangal", "Sport", 2016, "Hindi", "India", 8.4));
    insertMovie(Movie(0, "3 Idiots", "Comedy", 2009, "Hindi", "India", 8.4));
    insertMovie(Movie(0, "Lagaan", "Drama", 2001, "Hindi", "India", 8.1));
    insertMovie(Movie(0, "Mother India", "Drama", 1957, "Hindi", "India", 8.0));
    insertMovie(Movie(0, "Gangs of Wasseypur", "Crime", 2012, "Hindi", "India", 8.2));
    insertMovie(Movie(0, "3 Colours: Blue", "Drama", 1993, "French", "France", 7.9));
    insertMovie(Movie(0, "The Handmaiden", "Drama", 2016, "Korean", "South Korea", 8.1));
    insertMovie(Movie(0, "Memories of Murder", "Crime", 2003, "Korean", "South Korea", 8.1));
    insertMovie(Movie(0, "Infernal Affairs", "Crime", 2002, "Cantonese", "Hong Kong", 8.0));
    insertMovie(Movie(0, "Chungking Express", "Romance", 1994, "Cantonese", "Hong Kong", 8.1));
    insertMovie(Movie(0, "Hero", "Action", 2002, "Mandarin", "China", 7.9));
    insertMovie(Movie(0, "Crouching Tiger, Hidden Dragon", "Action", 2000, "Mandarin", "China", 7.9));
    insertMovie(Movie(0, "The Grandmaster", "Biography", 2013, "Mandarin", "China", 6.6));
    insertMovie(Movie(0, "A Prophet", "Crime", 2009, "French", "France", 7.9));
    insertMovie(Movie(0, "The Bourne Identity", "Action", 2002, "English", "USA", 7.9));
    insertMovie(Movie(0, "The Bourne Supremacy", "Action", 2004, "English", "USA", 7.7));
    insertMovie(Movie(0, "The Bourne Ultimatum", "Action", 2007, "English", "USA", 8.0));
    insertMovie(Movie(0, "Skyfall", "Action", 2012, "English", "UK", 7.8));
    insertMovie(Movie(0, "Casino Royale", "Action", 2006, "English", "UK", 8.0));
    insertMovie(Movie(0, "Goldfinger", "Action", 1964, "English", "UK", 7.7));
    insertMovie(Movie(0, "On Her Majesty's Secret Service", "Action", 1969, "English", "UK", 6.8));
    insertMovie(Movie(0, "Pan's Labyrinth", "Fantasy", 2006, "Spanish", "Mexico", 8.2));
    insertMovie(Movie(0, "The Witch", "Horror", 2015, "English", "USA", 6.9));
    insertMovie(Movie(0, "Hereditary", "Horror", 2018, "English", "USA", 7.3));
    insertMovie(Movie(0, "Get Out", "Horror", 2017, "English", "USA", 7.7));
    insertMovie(Movie(0, "It Follows", "Horror", 2014, "English", "USA", 6.8));
    insertMovie(Movie(0, "The Babadook", "Horror", 2014, "English", "Australia", 6.8));
    insertMovie(Movie(0, "The Exorcist", "Horror", 1973, "English", "USA", 8.0));
    insertMovie(Movie(0, "A Clockwork Orange", "Drama", 1971, "English", "UK", 8.3));
    insertMovie(Movie(0, "Full Metal Jacket", "War", 1987, "English", "USA", 8.3));
    insertMovie(Movie(0, "Apocalypse Now", "War", 1979, "English", "USA", 8.4));
    insertMovie(Movie(0, "Platoon", "War", 1986, "English", "USA", 7.8));
    insertMovie(Movie(0, "Paths of Glory", "War", 1957, "English", "USA", 8.4));
    insertMovie(Movie(0, "The Bridge on the River Kwai", "War", 1957, "English", "UK", 8.2));
    insertMovie(Movie(0, "The Good, the Bad and the Ugly", "Western", 1966, "Italian", "Italy", 8.8));
    insertMovie(Movie(0, "Once Upon a Time in the West", "Western", 1968, "Italian", "Italy", 8.5));
    insertMovie(Movie(0, "The Maltese Falcon", "Mystery", 1941, "English", "USA", 8.0));
    insertMovie(Movie(0, "Touch of Evil", "Crime", 1958, "English", "USA", 8.0));
    insertMovie(Movie(0, "Raging Bull", "Biography", 1980, "English", "USA", 8.2));
    insertMovie(Movie(0, "Taxi Driver", "Drama", 1976, "English", "USA", 8.3));
    insertMovie(Movie(0, "Good Will Hunting", "Drama", 1997, "English", "USA", 8.3));
    insertMovie(Movie(0, "The King's Speech", "History", 2010, "English", "UK", 8.0));
    insertMovie(Movie(0, "Slumdog Millionaire", "Drama", 2008, "English", "UK", 8.0));
    insertMovie(Movie(0, "Oldboy", "Thriller", 2003, "Korean", "South Korea", 8.4));
    insertMovie(Movie(0, "The Hunt", "Drama", 2012, "Danish", "Denmark", 8.3));
    insertMovie(Movie(0, "Persona", "Drama", 1966, "Swedish", "Sweden", 8.1));
    insertMovie(Movie(0, "The 400 Blows", "Drama", 1959, "French", "France", 8.0));
    insertMovie(Movie(0, "Breathless", "Crime", 1960, "French", "France", 7.8));
    insertMovie(Movie(0, "Blue Velvet", "Mystery", 1986, "English", "USA", 7.7));
    insertMovie(Movie(0, "Mulholland Drive", "Mystery", 2001, "English", "USA", 7.9));
    insertMovie(Movie(0, "The Lobster", "Comedy", 2015, "English", "Ireland", 7.1));
    insertMovie(Movie(0, "Drive", "Crime", 2011, "English", "USA", 7.8));
    insertMovie(Movie(0, "Blade Runner", "Sci-Fi", 1982, "English", "USA", 8.1));
    insertMovie(Movie(0, "There Will Be Blood", "Drama", 2007, "English", "USA", 8.2));
    insertMovie(Movie(0, "The Master", "Drama", 2012, "English", "USA", 7.1));
    insertMovie(Movie(0, "Birdman", "Drama", 2014, "English", "USA", 7.7));
    insertMovie(Movie(0, "The Wolf of Wall Street", "Biography", 2013, "English", "USA", 8.2));
    insertMovie(Movie(0, "The Great Beauty", "Drama", 2013, "Italian", "Italy", 7.7));
    insertMovie(Movie(0, "The Lives of Others", "Drama", 2006, "German", "Germany", 8.4));
    insertMovie(Movie(0, "The Third Man", "Mystery", 1949, "English", "UK", 8.2));
    insertMovie(Movie(0, "The Elephant Man", "Biography", 1980, "English", "USA", 8.1));
    insertMovie(Movie(0, "The Thin Red Line", "War", 1998, "English", "USA", 7.6));
    insertMovie(Movie(0, "Stand by Me", "Drama", 1986, "English", "USA", 8.1));
    insertMovie(Movie(0, "Big Fish", "Fantasy", 2003, "English", "USA", 8.0));
    insertMovie(Movie(0, "The Curious Case of Benjamin Button", "Drama", 2008, "English", "USA", 7.8));
    insertMovie(Movie(0, "The Prestige", "Drama", 2006, "English", "USA", 8.5));
    insertMovie(Movie(0, "Into the Wild", "Adventure", 2007, "English", "USA", 8.1));
    insertMovie(Movie(0, "Slacker", "Comedy", 1990, "English", "USA", 7.0));
    insertMovie(Movie(0, "The Social Network", "Drama", 2010, "English", "USA", 7.7));
    insertMovie(Movie(0, "Nocturnal Animals", "Thriller", 2016, "English", "USA", 7.0));
    insertMovie(Movie(0, "The Revenant", "Adventure", 2015, "English", "USA", 8.0));
    insertMovie(Movie(0, "The Imitation Game", "Biography", 2014, "English", "UK", 8.0));
    insertMovie(Movie(0, "The Theory of Everything", "Biography", 2014, "English", "UK", 7.7));
    insertMovie(Movie(0, "Spotlight", "Drama", 2015, "English", "USA", 8.1));
    insertMovie(Movie(0, "Argo", "Drama", 2012, "English", "USA", 7.7));
    insertMovie(Movie(0, "Zero Dark Thirty", "Drama", 2012, "English", "USA", 7.4));
    insertMovie(Movie(0, "Black Swan", "Drama", 2010, "English", "USA", 8.0));
    insertMovie(Movie(0, "The Pianist", "Drama", 2002, "English", "France", 8.5));
    insertMovie(Movie(0, "Life of Pi", "Adventure", 2012, "English", "USA", 7.9));
    insertMovie(Movie(0, "The Red Shoes", "Drama", 1948, "English", "UK", 8.0));
    insertMovie(Movie(0, "Rebecca", "Mystery", 1940, "English", "UK", 8.1));
    insertMovie(Movie(0, "Rebecca", "Mystery", 2020, "English", "France", 6.0));
    insertMovie(Movie(0, "The Secret in Their Eyes", "Crime", 2009, "Spanish", "Argentina", 8.2));
    insertMovie(Movie(0, "Wild Tales", "Comedy", 2014, "Spanish", "Argentina", 8.1));
    insertMovie(Movie(0, "The Motorcycle Diaries", "Biography", 2004, "Spanish", "Argentina", 7.8));
    insertMovie(Movie(0, "The Platform", "Horror", 2019, "Spanish", "Spain", 7.0));
    insertMovie(Movie(0, "The Orphanage", "Horror", 2007, "Spanish", "Spain", 7.4));
    insertMovie(Movie(0, "Volver", "Drama", 2006, "Spanish", "Spain", 7.6));
    insertMovie(Movie(0, "Talk to Her", "Drama", 2002, "Spanish", "Spain", 7.7));
    insertMovie(Movie(0, "All About My Mother", "Drama", 1999, "Spanish", "Spain", 7.6));
    insertMovie(Movie(0, "Biutiful", "Drama", 2010, "Spanish", "Spain", 7.4));
    insertMovie(Movie(0, "The Lives of Others", "Drama", 2006, "German", "Germany", 8.4));
    insertMovie(Movie(0, "Run Lola Run", "Thriller", 1998, "German", "Germany", 7.7));
    insertMovie(Movie(0, "Deutschland 83", "Drama", 2015, "German", "Germany", 8.1));
    insertMovie(Movie(0, "The Baader Meinhof Complex", "History", 2008, "German", "Germany", 7.3));
    insertMovie(Movie(0, "Good Bye Lenin!", "Comedy", 2003, "German", "Germany", 7.7));
    insertMovie(Movie(0, "Downfall", "Biography", 2004, "German", "Germany", 8.2));
    insertMovie(Movie(0, "The Lives of Others", "Drama", 2006, "German", "Germany", 8.4));
    insertMovie(Movie(0, "A Separation", "Drama", 2011, "Persian", "Iran", 8.3));
    insertMovie(Movie(0, "The Salesman", "Drama", 2016, "Persian", "Iran", 7.7));
    insertMovie(Movie(0, "Close-Up", "Documentary", 1990, "Persian", "Iran", 8.1));
    insertMovie(Movie(0, "Children of Heaven", "Family", 1997, "Persian", "Iran", 8.3));
    insertMovie(Movie(0, "Taste of Cherry", "Drama", 1997, "Persian", "Iran", 7.7));
    insertMovie(Movie(0, "The Color of Pomegranates", "Drama", 1969, "Armenian", "Armenia", 7.9));
    insertMovie(Movie(0, "The Wind Will Carry Us", "Drama", 1999, "Persian", "Iran", 7.8));
    insertMovie(Movie(0, "The Mirror", "Drama", 1975, "Persian", "Iran", 8.0));
    insertMovie(Movie(0, "The White Balloon", "Family", 1995, "Persian", "Iran", 7.4));
    insertMovie(Movie(0, "Spellbound", "Documentary", 2002, "English", "USA", 7.7));
    insertMovie(Movie(0, "Hoop Dreams", "Documentary", 1994, "English", "USA", 8.3));
    insertMovie(Movie(0, "Man on Wire", "Documentary", 2008, "English", "UK", 7.7));
    insertMovie(Movie(0, "Bowling for Columbine", "Documentary", 2002, "English", "USA", 7.6));
    insertMovie(Movie(0, "An Inconvenient Truth", "Documentary", 2006, "English", "USA", 7.4));
    insertMovie(Movie(0, "The Fog of War", "Documentary", 2003, "English", "USA", 7.6));
    insertMovie(Movie(0, "Searching for Sugar Man", "Documentary", 2012, "English", "Sweden", 8.2));
    insertMovie(Movie(0, "The Act of Killing", "Documentary", 2012, "Indonesian", "Indonesia", 8.2));
    insertMovie(Movie(0, "Grizzly Man", "Documentary", 2005, "English", "USA", 7.8));
    insertMovie(Movie(0, "The Cove", "Documentary", 2009, "English", "USA", 8.0));
    insertMovie(Movie(0, "20 Feet from Stardom", "Documentary", 2013, "English", "USA", 7.3));
    insertMovie(Movie(0, "Won't You Be My Neighbor?", "Documentary", 2018, "English", "USA", 8.1));
    insertMovie(Movie(0, "Fanny and Alexander", "Drama", 1982, "Swedish", "Sweden", 8.1));
    insertMovie(Movie(0, "Cries and Whispers", "Drama", 1972, "Swedish", "Sweden", 7.9));
    insertMovie(Movie(0, "Persona", "Drama", 1966, "Swedish", "Sweden", 8.1));
    insertMovie(Movie(0, "Wild Strawberries", "Drama", 1957, "Swedish", "Sweden", 8.2));
    insertMovie(Movie(0, "The Square", "Drama", 2017, "Swedish", "Sweden", 7.1));
    insertMovie(Movie(0, "Let the Right One In", "Horror", 2008, "Swedish", "Sweden", 7.9));
    insertMovie(Movie(0, "A Man Called Ove", "Comedy", 2015, "Swedish", "Sweden", 7.7));
    insertMovie(Movie(0, "The Host", "Sci-Fi", 2006, "Korean", "South Korea", 7.1));
    insertMovie(Movie(0, "Train to Busan", "Horror", 2016, "Korean", "South Korea", 7.6));
    insertMovie(Movie(0, "The Handmaiden", "Drama", 2016, "Korean", "South Korea", 8.1));
    insertMovie(Movie(0, "Oldboy", "Thriller", 2003, "Korean", "South Korea", 8.4));
    insertMovie(Movie(0, "The Wailing", "Horror", 2016, "Korean", "South Korea", 7.4));
    insertMovie(Movie(0, "Secret Sunshine", "Drama", 2007, "Korean", "South Korea", 7.5));
    insertMovie(Movie(0, "Poetry", "Drama", 2010, "Korean", "South Korea", 7.4));
    insertMovie(Movie(0, "Memories of Murder", "Crime", 2003, "Korean", "South Korea", 8.1));
    insertMovie(Movie(0, "A Brighter Summer Day", "Drama", 1991, "Mandarin", "Taiwan", 8.2));
    insertMovie(Movie(0, "Yi Yi", "Drama", 2000, "Mandarin", "Taiwan", 8.1));
    insertMovie(Movie(0, "Cemetery of Splendor", "Drama", 2015, "Thai", "Thailand", 7.4));
    insertMovie(Movie(0, "Uncle Boonmee Who Can Recall His Past Lives", "Drama", 2010, "Thai", "Thailand", 7.1));
    insertMovie(Movie(0, "Ong-Bak: Muay Thai Warrior", "Action", 2003, "Thai", "Thailand", 7.2));
    insertMovie(Movie(0, "The Last Emperor", "History", 1987, "English", "UK", 7.7));
    insertMovie(Movie(0, "Farewell My Concubine", "Drama", 1993, "Mandarin", "China", 8.1));
    insertMovie(Movie(0, "Raise the Red Lantern", "Drama", 1991, "Mandarin", "China", 7.6));
    insertMovie(Movie(0, "Still Life", "Drama", 2006, "Mandarin", "China", 7.3));
    insertMovie(Movie(0, "To Live", "Drama", 1994, "Mandarin", "China", 8.4));
    insertMovie(Movie(0, "The Story of Qiu Ju", "Drama", 1992, "Mandarin", "China", 7.3));
    insertMovie(Movie(0, "A Touch of Sin", "Crime", 2013, "Mandarin", "China", 7.1));
    insertMovie(Movie(0, "Infernal Affairs", "Crime", 2002, "Cantonese", "Hong Kong", 8.0));
    insertMovie(Movie(0, "In the Mood for Love", "Romance", 2000, "Cantonese", "Hong Kong", 8.1));
    insertMovie(Movie(0, "Farewell My Concubine", "Drama", 1993, "Mandarin", "China", 8.1));
    insertMovie(Movie(0, "The Killer", "Action", 1989, "Cantonese", "Hong Kong", 7.6));
    insertMovie(Movie(0, "Chungking Express", "Romance", 1994, "Cantonese", "Hong Kong", 8.1));
    insertMovie(Movie(0, "A Better Tomorrow", "Action", 1986, "Cantonese", "Hong Kong", 7.6));
    insertMovie(Movie(0, "The Good, the Bad and the Ugly", "Western", 1966, "Italian", "Italy", 8.8));
    insertMovie(Movie(0, "Once Upon a Time in America", "Crime", 1984, "English", "USA", 8.4));
    insertMovie(Movie(0, "Heat", "Crime", 1995, "English", "USA", 8.2));
    insertMovie(Movie(0, "L.A. Confidential", "Crime", 1997, "English", "USA", 8.2));
    insertMovie(Movie(0, "Se7en", "Crime", 1995, "English", "USA", 8.6));
    insertMovie(Movie(0, "The Girl with the Dragon Tattoo", "Mystery", 2011, "English", "USA", 7.8));
    insertMovie(Movie(0, "The Girl with the Dragon Tattoo", "Mystery", 2009, "Swedish", "Sweden", 7.8));
    insertMovie(Movie(0, "Zodiac", "Crime", 2007, "English", "USA", 7.7));
    insertMovie(Movie(0, "Prisoners", "Thriller", 2013, "English", "USA", 8.1));
    insertMovie(Movie(0, "Mystic River", "Drama", 2003, "English", "USA", 7.9));
    insertMovie(Movie(0, "Insomnia", "Mystery", 2002, "English", "USA", 7.2));
    insertMovie(Movie(0, "Gone Girl", "Mystery", 2014, "English", "USA", 8.1));
    insertMovie(Movie(0, "M", "Crime", 1931, "German", "Germany", 8.3));
    insertMovie(Movie(0, "The Cabinet of Dr. Caligari", "Horror", 1920, "German", "Germany", 8.0));
    insertMovie(Movie(0, "Nosferatu", "Horror", 1922, "German", "Germany", 7.9));
    insertMovie(Movie(0, "The Passion of Joan of Arc", "Drama", 1928, "French", "France", 8.1));
    insertMovie(Movie(0, "The Rules of the Game", "Drama", 1939, "French", "France", 8.1));
    insertMovie(Movie(0, "Children of Men", "Sci-Fi", 2006, "English", "UK", 7.9));
    insertMovie(Movie(0, "The Constant Gardener", "Drama", 2005, "English", "UK", 7.4));
    insertMovie(Movie(0, "Tinker Tailor Soldier Spy", "Mystery", 2011, "English", "UK", 7.1));
    insertMovie(Movie(0, "The Lives of Others", "Drama", 2006, "German", "Germany", 8.4));
    insertMovie(Movie(0, "Gomorrah", "Crime", 2008, "Italian", "Italy", 7.6));
    insertMovie(Movie(0, "The Secret of Kells", "Animation", 2009, "English", "Ireland", 7.6));
    insertMovie(Movie(0, "The Wind That Shakes the Barley", "Drama", 2006, "English", "Ireland", 7.6));
    insertMovie(Movie(0, "My Left Foot", "Biography", 1989, "English", "Ireland", 7.9));
    insertMovie(Movie(0, "The Commitments", "Comedy", 1991, "English", "Ireland", 7.6));
    insertMovie(Movie(0, "A Prophet", "Crime", 2009, "French", "France", 7.9));
    insertMovie(Movie(0, "The Intouchables", "Comedy", 2011, "French", "France", 8.5));
    insertMovie(Movie(0, "Blue Is the Warmest Color", "Romance", 2013, "French", "France", 7.7));
    insertMovie(Movie(0, "Amour", "Drama", 2012, "French", "France", 7.9));
    insertMovie(Movie(0, "Portrait of a Lady on Fire", "Romance", 2019, "French", "France", 7.8));
    insertMovie(Movie(0, "The Artist", "Comedy", 2011, "French", "France", 7.9));
    insertMovie(Movie(0, "The Diving Bell and the Butterfly", "Biography", 2007, "French", "France", 8.0));
    insertMovie(Movie(0, "The Lunchbox", "Romance", 2013, "Hindi", "India", 7.8));
    insertMovie(Movie(0, "Pather Panchali", "Drama", 1955, "Bengali", "India", 8.5));
    insertMovie(Movie(0, "The Apu Trilogy: Aparajito", "Drama", 1956, "Bengali", "India", 8.3));
    insertMovie(Movie(0, "The Apu Trilogy: Apur Sansar", "Drama", 1959, "Bengali", "India", 8.4));
    insertMovie(Movie(0, "Pyaasa", "Drama", 1957, "Hindi", "India", 8.3));
    insertMovie(Movie(0, "Mother India", "Drama", 1957, "Hindi", "India", 8.0));
    insertMovie(Movie(0, "Sholay", "Action", 1975, "Hindi", "India", 8.2));
    insertMovie(Movie(0, "Guide", "Drama", 1965, "Hindi", "India", 8.0));
    insertMovie(Movie(0, "Anand", "Drama", 1971, "Hindi", "India", 8.5));
    insertMovie(Movie(0, "Black", "Drama", 2005, "Hindi", "India", 8.2));
    insertMovie(Movie(0, "PK", "Comedy", 2014, "Hindi", "India", 8.1));
    insertMovie(Movie(0, "Queen", "Comedy", 2014, "Hindi", "India", 8.2));
    insertMovie(Movie(0, "Dilwale Dulhania Le Jayenge", "Romance", 1995, "Hindi", "India", 8.1));
    insertMovie(Movie(0, "Kabhi Kabhie", "Romance", 1976, "Hindi", "India", 7.2));
    insertMovie(Movie(0, "Dev.D", "Drama", 2009, "Hindi", "India", 7.6));
    insertMovie(Movie(0, "A Wednesday", "Thriller", 2008, "Hindi", "India", 8.2));
    insertMovie(Movie(0, "Haider", "Drama", 2014, "Hindi", "India", 7.6));
    insertMovie(Movie(0, "Masaan", "Drama", 2015, "Hindi", "India", 7.7));
    insertMovie(Movie(0, "Barfi!", "Comedy", 2012, "Hindi", "India", 8.1));
    insertMovie(Movie(0, "The Great Dictator", "Comedy", 1940, "English", "USA", 8.5));
    insertMovie(Movie(0, "Modern Times", "Comedy", 1936, "English", "USA", 8.5));
    insertMovie(Movie(0, "City Lights", "Comedy", 1931, "English", "USA", 8.5));
    insertMovie(Movie(0, "The Gold Rush", "Comedy", 1925, "English", "USA", 7.7));
    insertMovie(Movie(0, "Some Like It Hot", "Comedy", 1959, "English", "USA", 8.2));
    insertMovie(Movie(0, "Bringing Up Baby", "Comedy", 1938, "English", "USA", 7.9));
    insertMovie(Movie(0, "It Happened One Night", "Comedy", 1934, "English", "USA", 8.1));
    insertMovie(Movie(0, "The Philadelphia Story", "Comedy", 1940, "English", "USA", 8.0));
    insertMovie(Movie(0, "Sunrise: A Song of Two Humans", "Drama", 1927, "English", "USA", 8.1));
    insertMovie(Movie(0, "Metropolis", "Sci-Fi", 1927, "German", "Germany", 8.3));
    insertMovie(Movie(0, "The Jazz Singer", "Drama", 1927, "English", "USA", 6.5));
    insertMovie(Movie(0, "The General", "Comedy", 1926, "English", "USA", 8.1));
    insertMovie(Movie(0, "The Battleship Potemkin", "Drama", 1925, "Russian", "Russia", 8.0));
    insertMovie(Movie(0, "Battleship Potemkin", "Drama", 1925, "Russian", "Russia", 8.0));
    insertMovie(Movie(0, "Ivan the Terrible", "History", 1944, "Russian", "Russia", 8.0));
    insertMovie(Movie(0, "Andrei Rublev", "Drama", 1966, "Russian", "Russia", 8.3));
    insertMovie(Movie(0, "Solaris", "Sci-Fi", 1972, "Russian", "USSR", 8.1));
    insertMovie(Movie(0, "Stalker", "Sci-Fi", 1979, "Russian", "USSR", 8.2));
    insertMovie(Movie(0, "The Return", "Drama", 2003, "Russian", "Russia", 7.5));
    insertMovie(Movie(0, "Leviathan", "Drama", 2014, "Russian", "Russia", 7.6));
    insertMovie(Movie(0, "The Isle", "Horror", 2000, "Korean", "South Korea", 6.7));
    insertMovie(Movie(0, "The Host", "Sci-Fi", 2006, "Korean", "South Korea", 7.1));
    insertMovie(Movie(0, "The Chaser", "Crime", 2008, "Korean", "South Korea", 7.9));
    insertMovie(Movie(0, "The Man from Nowhere", "Action", 2010, "Korean", "South Korea", 7.8));
    insertMovie(Movie(0, "A Bittersweet Life", "Crime", 2005, "Korean", "South Korea", 7.6));
    insertMovie(Movie(0, "The Good, the Bad, the Weird", "Action", 2008, "Korean", "South Korea", 7.1));
    insertMovie(Movie(0, "The Handmaiden", "Drama", 2016, "Korean", "South Korea", 8.1));
    insertMovie(Movie(0, "I Saw the Devil", "Thriller", 2010, "Korean", "South Korea", 7.8));
    insertMovie(Movie(0, "Moon", "Sci-Fi", 2009, "English", "UK", 7.9));
    insertMovie(Movie(0, "Ex Machina", "Sci-Fi", 2014, "English", "UK", 7.7));
    insertMovie(Movie(0, "The King's Speech", "History", 2010, "English", "UK", 8.0));
    insertMovie(Movie(0, "The Imitation Game", "Biography", 2014, "English", "UK", 8.0));
    insertMovie(Movie(0, "Hugo", "Adventure", 2011, "English", "UK", 7.5));
    insertMovie(Movie(0, "The Damned United", "Sport", 2009, "English", "UK", 7.4));
    insertMovie(Movie(0, "The Full Monty", "Comedy", 1997, "English", "UK", 7.2));
    insertMovie(Movie(0, "Lock, Stock and Two Smoking Barrels", "Crime", 1998, "English", "UK", 8.2));
    insertMovie(Movie(0, "Snatch", "Crime", 2000, "English", "UK", 8.0));
    insertMovie(Movie(0, "Hot Fuzz", "Comedy", 2007, "English", "UK", 7.8));
    insertMovie(Movie(0, "Shaun of the Dead", "Comedy", 2004, "English", "UK", 7.9));
    insertMovie(Movie(0, "The Lobster", "Comedy", 2015, "English", "Ireland", 7.1));
    insertMovie(Movie(0, "Three Billboards Outside Ebbing, Missouri", "Drama", 2017, "English", "USA", 8.2));
    insertMovie(Movie(0, "Manchester by the Sea", "Drama", 2016, "English", "USA", 7.8));
    insertMovie(Movie(0, "Gone Baby Gone", "Crime", 2007, "English", "USA", 7.7));
    insertMovie(Movie(0, "Mystic River", "Drama", 2003, "English", "USA", 7.9));
    insertMovie(Movie(0, "The Green Mile", "Drama", 1999, "English", "USA", 8.6));
    insertMovie(Movie(0, "The Shawshank Redemption", "Drama", 1994, "English", "USA", 9.3));
    insertMovie(Movie(0, "The Godfather: Part II", "Crime", 1974, "English", "USA", 9.0));
    insertMovie(Movie(0, "The Godfather: Part III", "Crime", 1990, "English", "USA", 7.6));
    insertMovie(Movie(0, "Once Upon a Time in Hollywood", "Comedy", 2019, "English", "USA", 7.6));
    insertMovie(Movie(0, "Heat", "Crime", 1995, "English", "USA", 8.2));
    insertMovie(Movie(0, "Collateral", "Crime", 2004, "English", "USA", 7.5));
    insertMovie(Movie(0, "Michael Clayton", "Drama", 2007, "English", "USA", 7.3));
    insertMovie(Movie(0, "The Insider", "Drama", 1999, "English", "USA", 7.8));
    insertMovie(Movie(0, "The Social Network", "Drama", 2010, "English", "USA", 7.7));
    insertMovie(Movie(0, "Moneyball", "Drama", 2011, "English", "USA", 7.6));
    insertMovie(Movie(0, "The Fighter", "Biography", 2010, "English", "USA", 7.8));
    insertMovie(Movie(0, "Black Hawk Down", "War", 2001, "English", "USA", 7.7));
    insertMovie(Movie(0, "Zero Dark Thirty", "Drama", 2012, "English", "USA", 7.4));
    insertMovie(Movie(0, "The Hurt Locker", "War", 2008, "English", "USA", 7.6));
    insertMovie(Movie(0, "Argo", "Drama", 2012, "English", "USA", 7.7));
    insertMovie(Movie(0, "The Big Short", "Biography", 2015, "English", "USA", 7.8));
    insertMovie(Movie(0, "Wolf of Wall Street", "Biography", 2013, "English", "USA", 8.2));
    insertMovie(Movie(0, "Spotlight", "Drama", 2015, "English", "USA", 8.1));
    insertMovie(Movie(0, "The King's Speech", "History", 2010, "English", "UK", 8.0));
    insertMovie(Movie(0, "The Queen", "Biography", 2006, "English", "UK", 7.3));
    insertMovie(Movie(0, "The Imitation Game", "Biography", 2014, "English", "UK", 8.0));
    insertMovie(Movie(0, "Lion", "Drama", 2016, "English", "Australia", 8.0));
    insertMovie(Movie(0, "The Piano", "Drama", 1993, "English", "New Zealand", 7.6));
    insertMovie(Movie(0, "Rabbit-Proof Fence", "Drama", 2002, "English", "Australia", 7.5));
    insertMovie(Movie(0, "Animal Kingdom", "Crime", 2010, "English", "Australia", 7.3));
    insertMovie(Movie(0, "The Castle", "Comedy", 1997, "English", "Australia", 7.4));
    insertMovie(Movie(0, "Muriel's Wedding", "Comedy", 1994, "English", "Australia", 7.1));
    insertMovie(Movie(0, "The Dish", "Comedy", 2000, "English", "Australia", 7.3));
    insertMovie(Movie(0, "Hunt for the Wilderpeople", "Comedy", 2016, "English", "New Zealand", 7.9));
    insertMovie(Movie(0, "Once Were Warriors", "Drama", 1994, "English", "New Zealand", 7.9));
    insertMovie(Movie(0, "Heavenly Creatures", "Drama", 1994, "English", "New Zealand", 7.4));
    insertMovie(Movie(0, "The Piano", "Drama", 1993, "English", "New Zealand", 7.6));
    insertMovie(Movie(0, "The Last of the Mohicans", "Adventure", 1992, "English", "USA", 7.7));
    insertMovie(Movie(0, "Braveheart", "History", 1995, "English", "USA", 8.3));
    insertMovie(Movie(0, "Gladiator", "Action", 2000, "English", "USA", 8.5));
    insertMovie(Movie(0, "Troy", "Action", 2004, "English", "USA", 7.2));
    insertMovie(Movie(0, "Kingdom of Heaven", "History", 2005, "English", "USA", 7.2));
    insertMovie(Movie(0, "300", "Action", 2006, "English", "USA", 7.6));
    insertMovie(Movie(0, "Alexander", "History", 2004, "English", "USA", 5.6));
    insertMovie(Movie(0, "The Last Samurai", "Drama", 2003, "English", "USA", 7.7));
    insertMovie(Movie(0, "Memoirs of a Geisha", "Drama", 2005, "English", "USA", 7.4));
    insertMovie(Movie(0, "Crouching Tiger, Hidden Dragon", "Action", 2000, "Mandarin", "China", 7.9));
    insertMovie(Movie(0, "Hero", "Action", 2002, "Mandarin", "China", 7.9));
    insertMovie(Movie(0, "House of Flying Daggers", "Action", 2004, "Mandarin", "China", 7.5));
    insertMovie(Movie(0, "Raise the Red Lantern", "Drama", 1991, "Mandarin", "China", 7.6));
    insertMovie(Movie(0, "Red Cliff", "War", 2008, "Mandarin", "China", 7.5));
    insertMovie(Movie(0, "The Last Emperor", "History", 1987, "English", "UK", 7.7));
    insertMovie(Movie(0, "The Great Wall", "Action", 2016, "English", "China", 5.9));
    insertMovie(Movie(0, "Ip Man", "Biography", 2008, "Cantonese", "Hong Kong", 8.0));
    insertMovie(Movie(0, "Ip Man 2", "Biography", 2010, "Cantonese", "Hong Kong", 7.8));
    insertMovie(Movie(0, "Ip Man 3", "Biography", 2015, "Cantonese", "Hong Kong", 7.1));
    insertMovie(Movie(0, "The Warlords", "Action", 2007, "Mandarin", "China", 6.6));
    insertMovie(Movie(0, "Hero", "Action", 2002, "Mandarin", "China", 7.9));
    insertMovie(Movie(0, "The Assassin", "Drama", 2015, "Mandarin", "China", 6.3));
    insertMovie(Movie(0, "The Great Beauty", "Drama", 2013, "Italian", "Italy", 7.7));
    insertMovie(Movie(0, "La Dolce Vita", "Drama", 1960, "Italian", "Italy", 8.0));
    insertMovie(Movie(0, "8½", "Drama", 1963, "Italian", "Italy", 8.0));
    insertMovie(Movie(0, "Bicycle Thieves", "Drama", 1948, "Italian", "Italy", 8.3));
    insertMovie(Movie(0, "The Leopard", "Drama", 1963, "Italian", "Italy", 8.0));
    insertMovie(Movie(0, "Rome, Open City", "Drama", 1945, "Italian", "Italy", 8.0));
    insertMovie(Movie(0, "Life Is Beautiful", "Comedy", 1997, "Italian", "Italy", 8.6));
    insertMovie(Movie(0, "Cinema Paradiso", "Drama", 1988, "Italian", "Italy", 8.5));
    insertMovie(Movie(0, "Il Postino", "Romance", 1994, "Italian", "Italy", 7.6));
    insertMovie(Movie(0, "The Great Beauty", "Drama", 2013, "Italian", "Italy", 7.7));
    insertMovie(Movie(0, "The Conformist", "Drama", 1970, "Italian", "Italy", 8.0));
    insertMovie(Movie(0, "Days of Heaven", "Drama", 1978, "English", "USA", 7.8));
    insertMovie(Movie(0, "Badlands", "Crime", 1973, "English", "USA", 7.6));
    insertMovie(Movie(0, "Paris, Texas", "Drama", 1984, "English", "USA", 8.1));
    insertMovie(Movie(0, "Blue Velvet", "Mystery", 1986, "English", "USA", 7.7));
    insertMovie(Movie(0, "Eraserhead", "Horror", 1977, "English", "USA", 7.4));
    insertMovie(Movie(0, "Mulholland Drive", "Mystery", 2001, "English", "USA", 7.9));
    insertMovie(Movie(0, "Lost Highway", "Mystery", 1997, "English", "USA", 7.6));
    insertMovie(Movie(0, "Twin Peaks: Fire Walk with Me", "Mystery", 1992, "English", "USA", 6.8));
    insertMovie(Movie(0, "Blue is the Warmest Color", "Romance", 2013, "French", "France", 7.7));
    insertMovie(Movie(0, "The Dreamers", "Drama", 2003, "English", "France", 7.3));
    insertMovie(Movie(0, "Hannah and Her Sisters", "Comedy", 1986, "English", "USA", 7.9));
    insertMovie(Movie(0, "Annie Hall", "Comedy", 1977, "English", "USA", 8.0));
    insertMovie(Movie(0, "Manhattan", "Comedy", 1979, "English", "USA", 7.9));
    insertMovie(Movie(0, "Crimes and Misdemeanors", "Drama", 1989, "English", "USA", 7.9));
    insertMovie(Movie(0, "Zelig", "Comedy", 1983, "English", "USA", 7.5));
    insertMovie(Movie(0, "Husbands and Wives", "Drama", 1992, "English", "USA", 7.4));
    insertMovie(Movie(0, "Radio Days", "Comedy", 1987, "English", "USA", 7.6));
    insertMovie(Movie(0, "The Royal Tenenbaums", "Comedy", 2001, "English", "USA", 7.6));
    insertMovie(Movie(0, "Rushmore", "Comedy", 1998, "English", "USA", 7.7));
    insertMovie(Movie(0, "The Grand Budapest Hotel", "Comedy", 2014, "English", "USA", 8.1));
    insertMovie(Movie(0, "Moonrise Kingdom", "Comedy", 2012, "English", "USA", 7.8));
    insertMovie(Movie(0, "The Life Aquatic with Steve Zissou", "Comedy", 2004, "English", "USA", 7.3));
    insertMovie(Movie(0, "The Darjeeling Limited", "Comedy", 2007, "English", "USA", 7.2));
    insertMovie(Movie(0, "Isle of Dogs", "Animation", 2018, "English", "USA", 7.8));
    insertMovie(Movie(0, "Fantastic Mr. Fox", "Animation", 2009, "English", "USA", 7.9));
    insertMovie(Movie(0, "The Royal Tenenbaums", "Comedy", 2001, "English", "USA", 7.6));
    insertMovie(Movie(0, "Kubo and the Two Strings", "Animation", 2016, "English", "USA", 7.8));
    insertMovie(Movie(0, "Coraline", "Animation", 2009, "English", "USA", 7.7));
    insertMovie(Movie(0, "The Nightmare Before Christmas", "Animation", 1993, "English", "USA", 8.0));
    insertMovie(Movie(0, "Edward Scissorhands", "Fantasy", 1990, "English", "USA", 7.9));
    insertMovie(Movie(0, "Big", "Comedy", 1988, "English", "USA", 7.3));
    insertMovie(Movie(0, "Beetlejuice", "Comedy", 1988, "English", "USA", 7.5));
    insertMovie(Movie(0, "Batman", "Action", 1989, "English", "USA", 7.5));
    insertMovie(Movie(0, "Batman Returns", "Action", 1992, "English", "USA", 7.0));
    insertMovie(Movie(0, "Batman Forever", "Action", 1995, "English", "USA", 5.4));
    insertMovie(Movie(0, "Batman Begins", "Action", 2005, "English", "USA", 8.2));
    insertMovie(Movie(0, "The Dark Knight Rises", "Action", 2012, "English", "USA", 8.4));
    insertMovie(Movie(0, "Jaws", "Thriller", 1975, "English", "USA", 8.0));
    insertMovie(Movie(0, "Close Encounters of the Third Kind", "Sci-Fi", 1977, "English", "USA", 7.6));
    insertMovie(Movie(0, "E.T. the Extra-Terrestrial", "Family", 1982, "English", "USA", 7.8));
    insertMovie(Movie(0, "The Goonies", "Adventure", 1985, "English", "USA", 7.8));
    insertMovie(Movie(0, "Stand by Me", "Drama", 1986, "English", "USA", 8.1));
    insertMovie(Movie(0, "The Thing", "Horror", 1982, "English", "USA", 8.1));
    insertMovie(Movie(0, "The Fly", "Horror", 1986, "English", "USA", 7.6));
    insertMovie(Movie(0, "Brazil", "Sci-Fi", 1985, "English", "UK", 7.9));
    insertMovie(Movie(0, "The Last Picture Show", "Drama", 1971, "English", "USA", 8.0));
    insertMovie(Movie(0, "One Flew Over the Cuckoo's Nest", "Drama", 1975, "English", "USA", 8.7));
    insertMovie(Movie(0, "The Graduate", "Comedy", 1967, "English", "USA", 8.0));
    insertMovie(Movie(0, "Easy Rider", "Drama", 1969, "English", "USA", 7.4));
    insertMovie(Movie(0, "Bonnie and Clyde", "Crime", 1967, "English", "USA", 7.8));
    insertMovie(Movie(0, "Taxi Driver", "Drama", 1976, "English", "USA", 8.3));
    insertMovie(Movie(0, "Rashomon", "Drama", 1950, "Japanese", "Japan", 8.2));
    insertMovie(Movie(0, "Seven Samurai", "Drama", 1954, "Japanese", "Japan", 8.6));
    insertMovie(Movie(0, "Yojimbo", "Action", 1961, "Japanese", "Japan", 8.2));
    insertMovie(Movie(0, "Sanjuro", "Action", 1962, "Japanese", "Japan", 7.7));
    insertMovie(Movie(0, "Hidden Fortress", "Adventure", 1958, "Japanese", "Japan", 7.9));
    insertMovie(Movie(0, "Ran", "Drama", 1985, "Japanese", "Japan", 8.2));
    insertMovie(Movie(0, "Kagemusha", "Drama", 1980, "Japanese", "Japan", 7.7));
    insertMovie(Movie(0, "Throne of Blood", "Drama", 1957, "Japanese", "Japan", 8.1));
    insertMovie(Movie(0, "Ikiru", "Drama", 1952, "Japanese", "Japan", 8.3));
    insertMovie(Movie(0, "Tokyo Story", "Drama", 1953, "Japanese", "Japan", 8.2));
    insertMovie(Movie(0, "High and Low", "Crime", 1963, "Japanese", "Japan", 8.2));
    insertMovie(Movie(0, "The Human Condition I: No Greater Love", "Drama", 1959, "Japanese", "Japan", 8.2));
    insertMovie(Movie(0, "The Human Condition II: Road to Eternity", "Drama", 1959, "Japanese", "Japan", 8.2));
    insertMovie(Movie(0, "The Human Condition III: A Man's Desire", "Drama", 1961, "Japanese", "Japan", 8.2));
    insertMovie(Movie(0, "Ran", "Drama", 1985, "Japanese", "Japan", 8.2));
    insertMovie(Movie(0, "Princess Mononoke", "Animation", 1997, "Japanese", "Japan", 8.4));
    insertMovie(Movie(0, "Howl's Moving Castle", "Animation", 2004, "Japanese", "Japan", 8.2));
    insertMovie(Movie(0, "Princess Mononoke", "Animation", 1997, "Japanese", "Japan", 8.4));
    insertMovie(Movie(0, "The Tale of the Princess Kaguya", "Animation", 2013, "Japanese", "Japan", 8.0));
    insertMovie(Movie(0, "When Marnie Was There", "Animation", 2014, "Japanese", "Japan", 7.7));
    insertMovie(Movie(0, "The Wind Rises", "Animation", 2013, "Japanese", "Japan", 7.8));
    insertMovie(Movie(0, "Ponyo", "Animation", 2008, "Japanese", "Japan", 7.7));
    insertMovie(Movie(0, "From Up on Poppy Hill", "Animation", 2011, "Japanese", "Japan", 7.3));
    insertMovie(Movie(0, "The Red Turtle", "Animation", 2016, "No Dialogue", "France", 7.6));
    insertMovie(Movie(0, "Song of the Sea", "Animation", 2014, "English", "Ireland", 8.0));
    insertMovie(Movie(0, "The Breadwinner", "Animation", 2017, "English", "Ireland", 7.6));
    insertMovie(Movie(0, "Persepolis", "Animation", 2007, "French", "France", 8.0));
    insertMovie(Movie(0, "Waltz with Bashir", "Animation", 2008, "Hebrew", "Israel", 8.0));
    insertMovie(Movie(0, "The Prophet", "Animation", 2014, "English", "Lebanon", 7.0));
    insertMovie(Movie(0, "Ferdinand", "Animation", 2017, "English", "USA", 6.7));
    insertMovie(Movie(0, "The Lego Movie", "Animation", 2014, "English", "USA", 7.7));
    insertMovie(Movie(0, "The Lego Batman Movie", "Animation", 2017, "English", "USA", 7.3));
    insertMovie(Movie(0, "The Lego Ninjago Movie", "Animation", 2017, "English", "USA", 5.1));
    insertMovie(Movie(0, "Anomalisa", "Animation", 2015, "English", "USA", 7.3));
    insertMovie(Movie(0, "Waking Life", "Animation", 2001, "English", "USA", 7.7));
    insertMovie(Movie(0, "The Triplets of Belleville", "Animation", 2003, "French", "France", 7.8));
    insertMovie(Movie(0, "Persepolis", "Animation", 2007, "Farsi", "France", 8.0));
    insertMovie(Movie(0, "The Illusionist", "Animation", 2010, "French", "France", 7.6));
    insertMovie(Movie(0, "A Silent Voice", "Animation", 2016, "Japanese", "Japan", 8.2));
    insertMovie(Movie(0, "Your Name", "Animation", 2016, "Japanese", "Japan", 8.4));
    insertMovie(Movie(0, "Weathering with You", "Animation", 2019, "Japanese", "Japan", 7.6));
    insertMovie(Movie(0, "The Girl Who Leapt Through Time", "Animation", 2006, "Japanese", "Japan", 7.7));
    insertMovie(Movie(0, "The Place Promised in Our Early Days", "Animation", 2004, "Japanese", "Japan", 7.2));
    insertMovie(Movie(0, "Wolf Children", "Animation", 2012, "Japanese", "Japan", 8.1));
    insertMovie(Movie(0, "A Silent Voice", "Animation", 2016, "Japanese", "Japan", 8.2));
    insertMovie(Movie(0, "Perfect Blue", "Animation", 1997, "Japanese", "Japan", 8.0));
    insertMovie(Movie(0, "Paprika", "Animation", 2006, "Japanese", "Japan", 7.7));
    insertMovie(Movie(0, "The Girl Who Leapt Through Time", "Animation", 2006, "Japanese", "Japan", 7.7));
    insertMovie(Movie(0, "Millennium Actress", "Animation", 2001, "Japanese", "Japan", 7.9));
    insertMovie(Movie(0, "Grave of the Fireflies", "Animation", 1988, "Japanese", "Japan", 8.5));
    insertMovie(Movie(0, "Only Yesterday", "Animation", 1991, "Japanese", "Japan", 7.6));
    insertMovie(Movie(0, "Whisper of the Heart", "Animation", 1995, "Japanese", "Japan", 7.9));
    insertMovie(Movie(0, "The Secret World of Arrietty", "Animation", 2010, "Japanese", "Japan", 7.7));
    insertMovie(Movie(0, "When Marnie Was There", "Animation", 2014, "Japanese", "Japan", 7.7));
    insertMovie(Movie(0, "The Wind Rises", "Animation", 2013, "Japanese", "Japan", 7.8));
    insertMovie(Movie(0, "The Tale of the Princess Kaguya", "Animation", 2013, "Japanese", "Japan", 8.0));
    insertMovie(Movie(0, "The Catcher Was a Spy", "Biography", 2018, "English", "USA", 6.2));
    insertMovie(Movie(0, "The Post", "Drama", 2017, "English", "USA", 7.2));
    insertMovie(Movie(0, "Sully", "Biography", 2016, "English", "USA", 7.4));
    insertMovie(Movie(0, "Captain Phillips", "Drama", 2013, "English", "USA", 7.8));
    insertMovie(Movie(0, "Lincoln", "History", 2012, "English", "USA", 7.3));
    insertMovie(Movie(0, "Bridge of Spies", "Drama", 2015, "English", "USA", 7.6));
    insertMovie(Movie(0, "Amistad", "History", 1997, "English", "USA", 6.8));
    insertMovie(Movie(0, "12 Years a Slave", "History", 2013, "English", "UK", 8.1));
    insertMovie(Movie(0, "Selma", "History", 2014, "English", "USA", 7.5));
    insertMovie(Movie(0, "Malcolm X", "Biography", 1992, "English", "USA", 7.7));
    insertMovie(Movie(0, "The Hurricane", "Biography", 1999, "English", "USA", 7.6));
    insertMovie(Movie(0, "The Last King of Scotland", "Biography", 2006, "English", "UK", 7.7));
    insertMovie(Movie(0, "The Constant Gardener", "Drama", 2005, "English", "UK", 7.4));
    insertMovie(Movie(0, "The Reader", "Drama", 2008, "English", "Germany", 7.6));
    insertMovie(Movie(0, "The Pianist", "Drama", 2002, "English", "France", 8.5));
    insertMovie(Movie(0, "The Boy in the Striped Pyjamas", "Drama", 2008, "English", "UK", 7.8));
    insertMovie(Movie(0, "Schindler's List", "History", 1993, "English", "USA", 8.9));
    insertMovie(Movie(0, "The Book Thief", "Drama", 2013, "English", "USA", 7.6));
    insertMovie(Movie(0, "Life Is Beautiful", "Comedy", 1997, "Italian", "Italy", 8.6));
    insertMovie(Movie(0, "The Merchant of Venice", "Drama", 2004, "English", "UK", 6.3));
    insertMovie(Movie(0, "Hamlet", "Drama", 1996, "English", "UK", 6.4));
    insertMovie(Movie(0, "O Brother, Where Art Thou?", "Comedy", 2000, "English", "USA", 7.7));
    insertMovie(Movie(0, "Fargo", "Crime", 1996, "English", "USA", 8.1));
    insertMovie(Movie(0, "Inside Llewyn Davis", "Drama", 2013, "English", "USA", 7.5));
    insertMovie(Movie(0, "No Country for Old Men", "Crime", 2007, "English", "USA", 8.1));
    insertMovie(Movie(0, "There Will Be Blood", "Drama", 2007, "English", "USA", 8.2));
    insertMovie(Movie(0, "Magnolia", "Drama", 1999, "English", "USA", 8.0));
    insertMovie(Movie(0, "Boogie Nights", "Drama", 1997, "English", "USA", 7.9));
    insertMovie(Movie(0, "The Master", "Drama", 2012, "English", "USA", 7.1));
    insertMovie(Movie(0, "The Social Network", "Drama", 2010, "English", "USA", 7.7));
    insertMovie(Movie(0, "Shutter Island", "Mystery", 2010, "English", "USA", 8.1));
    insertMovie(Movie(0, "Inception", "Sci-Fi", 2010, "English", "USA", 8.8));
    insertMovie(Movie(0, "Dunkirk", "War", 2017, "English", "UK", 7.9));
    insertMovie(Movie(0, "Following", "Crime", 1998, "English", "UK", 7.5));
    insertMovie(Movie(0, "The Prestige", "Drama", 2006, "English", "USA", 8.5));
    insertMovie(Movie(0, "The Illusionist", "Mystery", 2006, "English", "USA", 6.9));
    insertMovie(Movie(0, "The Ladykillers", "Comedy", 1955, "English", "UK", 7.6));
    insertMovie(Movie(0, "The Man Who Would Be King", "Adventure", 1975, "English", "UK", 7.8));
    insertMovie(Movie(0, "The Wicker Man", "Horror", 1973, "English", "UK", 7.5));
    insertMovie(Movie(0, "The Omen", "Horror", 1976, "English", "USA", 7.5));
    insertMovie(Movie(0, "Rosemary's Baby", "Horror", 1968, "English", "USA", 8.0));
    insertMovie(Movie(0, "The Exorcist", "Horror", 1973, "English", "USA", 8.0));
    insertMovie(Movie(0, "Poltergeist", "Horror", 1982, "English", "USA", 7.4));
    insertMovie(Movie(0, "The Conjuring", "Horror", 2013, "English", "USA", 7.5));
    insertMovie(Movie(0, "The Conjuring 2", "Horror", 2016, "English", "USA", 7.3));
    insertMovie(Movie(0, "Insidious", "Horror", 2010, "English", "USA", 6.8));
    insertMovie(Movie(0, "Sinister", "Horror", 2012, "English", "USA", 6.8));
    insertMovie(Movie(0, "The Others", "Horror", 2001, "English", "Spain", 7.6));
    insertMovie(Movie(0, "The Ring", "Horror", 2002, "English", "USA", 7.1));
    insertMovie(Movie(0, "The Grudge", "Horror", 2004, "English", "USA", 5.9));
    insertMovie(Movie(0, "Ringu", "Horror", 1998, "Japanese", "Japan", 7.2));
    insertMovie(Movie(0, "Ju-on: The Grudge", "Horror", 2002, "Japanese", "Japan", 5.9));
    insertMovie(Movie(0, "House", "Horror", 1977, "Japanese", "Japan", 6.9));
    insertMovie(Movie(0, "Audition", "Horror", 1999, "Japanese", "Japan", 7.2));
    insertMovie(Movie(0, "Battle Royale", "Action", 2000, "Japanese", "Japan", 7.6));
    insertMovie(Movie(0, "Confessions", "Drama", 2010, "Japanese", "Japan", 7.7));
    insertMovie(Movie(0, "Shoplifters", "Drama", 2018, "Japanese", "Japan", 7.8));
    insertMovie(Movie(0, "Like Father, Like Son", "Drama", 2013, "Japanese", "Japan", 7.7));
    insertMovie(Movie(0, "Nobody Knows", "Drama", 2004, "Japanese", "Japan", 8.1));
    insertMovie(Movie(0, "Departures", "Drama", 2008, "Japanese", "Japan", 8.1));
    insertMovie(Movie(0, "Tokyo Sonata", "Drama", 2008, "Japanese", "Japan", 7.2));
    insertMovie(Movie(0, "The Twilight Samurai", "Drama", 2002, "Japanese", "Japan", 8.0));
    insertMovie(Movie(0, "The Hidden Fortress", "Adventure", 1958, "Japanese", "Japan", 7.9));
    insertMovie(Movie(0, "The Last Wave", "Drama", 1977, "English", "Australia", 6.8));
    insertMovie(Movie(0, "Walkabout", "Adventure", 1971, "English", "Australia", 7.7));
    insertMovie(Movie(0, "The Proposition", "Western", 2005, "English", "Australia", 7.5));
    insertMovie(Movie(0, "The Rover", "Drama", 2014, "English", "Australia", 6.0));
    insertMovie(Movie(0, "Predestination", "Sci-Fi", 2014, "English", "Australia", 7.5));
    insertMovie(Movie(0, "Snowtown", "Crime", 2011, "English", "Australia", 6.4));
    insertMovie(Movie(0, "Animal Kingdom", "Crime", 2010, "English", "Australia", 7.3));
    insertMovie(Movie(0, "The Babadook", "Horror", 2014, "English", "Australia", 6.8));
    insertMovie(Movie(0, "Kill Bill: Vol. 1", "Action", 2003, "English", "USA", 8.1));
    insertMovie(Movie(0, "Kill Bill: Vol. 2", "Action", 2004, "English", "USA", 8.0));
    insertMovie(Movie(0, "Pulp Fiction", "Crime", 1994, "English", "USA", 8.9));
    insertMovie(Movie(0, "Reservoir Dogs", "Crime", 1992, "English", "USA", 8.3));
    insertMovie(Movie(0, "Jackie Brown", "Crime", 1997, "English", "USA", 7.5));
    insertMovie(Movie(0, "Inglourious Basterds", "War", 2009, "English", "USA", 8.3));
    insertMovie(Movie(0, "Django Unchained", "Western", 2012, "English", "USA", 8.4));
    insertMovie(Movie(0, "The Hateful Eight", "Western", 2015, "English", "USA", 7.8));
    insertMovie(Movie(0, "Once Upon a Time in Hollywood", "Comedy", 2019, "English", "USA", 7.6));
    insertMovie(Movie(0, "The Magnificent Seven", "Western", 1960, "English", "USA", 7.8));
    insertMovie(Movie(0, "Unforgiven", "Western", 1992, "English", "USA", 8.2));
    insertMovie(Movie(0, "True Grit", "Western", 2010, "English", "USA", 7.6));
    insertMovie(Movie(0, "No Country for Old Men", "Crime", 2007, "English", "USA", 8.1));
    insertMovie(Movie(0, "The Proposition", "Western", 2005, "English", "Australia", 7.5));
    insertMovie(Movie(0, "The Assassination of Jesse James by the Coward Robert Ford", "Western", 2007, "English", "USA", 7.5));
    insertMovie(Movie(0, "Tombstone", "Western", 1993, "English", "USA", 7.7));
    insertMovie(Movie(0, "3:10 to Yuma", "Western", 2007, "English", "USA", 7.7));
    insertMovie(Movie(0, "The Big Country", "Western", 1958, "English", "USA", 7.6));
    insertMovie(Movie(0, "High Noon", "Western", 1952, "English", "USA", 8.0));
    insertMovie(Movie(0, "Shane", "Western", 1953, "English", "USA", 7.8));
    insertMovie(Movie(0, "The Searchers", "Western", 1956, "English", "USA", 7.9));
    insertMovie(Movie(0, "The Man Who Shot Liberty Valance", "Western", 1962, "English", "USA", 7.8));
    insertMovie(Movie(0, "The Wild Bunch", "Western", 1969, "English", "USA", 7.9));
    insertMovie(Movie(0, "Butch Cassidy and the Sundance Kid", "Western", 1969, "English", "USA", 8.0));
    insertMovie(Movie(0, "Pat Garrett and Billy the Kid", "Western", 1973, "English", "USA", 6.9));
    insertMovie(Movie(0, "The Outlaw Josey Wales", "Western", 1976, "English", "USA", 7.8));
    insertMovie(Movie(0, "The Good, the Bad and the Ugly", "Western", 1966, "Italian", "Italy", 8.8));
    insertMovie(Movie(0, "For a Few Dollars More", "Western", 1965, "Italian", "Italy", 8.3));
    insertMovie(Movie(0, "A Fistful of Dollars", "Western", 1964, "Italian", "Italy", 8.0));
    insertMovie(Movie(0, "Once Upon a Time in the West", "Western", 1968, "Italian", "Italy", 8.5));
    insertMovie(Movie(0, "Dances with Wolves", "Western", 1990, "English", "USA", 8.0));
    insertMovie(Movie(0, "The Revenant", "Adventure", 2015, "English", "USA", 8.0));
    insertMovie(Movie(0, "The Last of the Mohicans", "Adventure", 1992, "English", "USA", 7.7));
    insertMovie(Movie(0, "The New World", "Drama", 2005, "English", "USA", 6.8));
    insertMovie(Movie(0, "Apocalypto", "Adventure", 2006, "Yucatec Maya", "USA", 7.8));
    insertMovie(Movie(0, "The Mission", "Drama", 1986, "English", "UK", 7.4));
    insertMovie(Movie(0, "The Last Emperor", "History", 1987, "English", "UK", 7.7));


    std::cout << "Sample data populated successfully!" << std::endl;
}

int DatabaseManager::getLastInsertId()
{
    return static_cast<int>(sqlite3_last_insert_rowid(db));
}