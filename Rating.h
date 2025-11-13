#ifndef RATING_H
#define RATING_H

class Rating {
private:
    int userId;
    int movieId;
    double ratingValue;

public:
    // Constructors
    Rating();
    Rating(int userId, int movieId, double ratingValue);

    // Getters
    int getUserId() const;
    int getMovieId() const;
    double getRatingValue() const;

    // Setters
    void setUserId(int id);
    void setMovieId(int id);
    void setRatingValue(double value);
};

#endif // RATING_H