#ifndef USER_H
#define USER_H

#include <string>
#include <vector>
#include "Movie.h"

class User {
private:
    int userId;
    std::string name;
    std::vector<int> watchedMovies;

public:
    // Constructors
    User();
    User(int id, const std::string& name);

    // Getters
    int getUserId() const;
    std::string getName() const;
    std::vector<int> getWatchedMovies() const;

    // Setters
    void setUserId(int id);
    void setName(const std::string& name);

    // Methods
    void addWatchedMovie(int movieId);
    void displayInfo() const;
    bool hasWatchedMovie(int movieId) const;
};

#endif // USER_H