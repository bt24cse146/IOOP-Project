#include "Rating.h"

// Default constructor
Rating::Rating() : userId(0), movieId(0), ratingValue(0.0) {}

// Parameterized constructor
Rating::Rating(int userId, int movieId, double ratingValue)
    : userId(userId), movieId(movieId), ratingValue(ratingValue) {}

// Getters
int Rating::getUserId() const { return userId; }
int Rating::getMovieId() const { return movieId; }
double Rating::getRatingValue() const { return ratingValue; }

// Setters
void Rating::setUserId(int id) { userId = id; }
void Rating::setMovieId(int id) { movieId = id; }
void Rating::setRatingValue(double value) { ratingValue = value; }