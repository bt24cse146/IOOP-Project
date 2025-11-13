#ifndef MOVIE_H
#define MOVIE_H

#include <string>
#include <iostream>
#include <iomanip> // NEW: Added for better text formatting in displayInfo

class Movie {
private:
    int movieId;
    std::string title;
    std::string genre;
    int releaseYear; // NEW: Added release year
    std::string language;  // NEW: Added language
    std::string region;    // NEW: Added region
    double rating;

public:
    // Constructors
    Movie();
    // UPDATED: Constructor now takes all new fields
    Movie(int id, const std::string& title, const std::string& genre, 
          int year, const std::string& lang, const std::string& reg, double rating);

    // Getters
    int getMovieId() const;
    std::string getTitle() const;
    std::string getGenre() const;
    double getRating() const;
    int getReleaseYear() const; // NEW
    std::string getLanguage() const; // NEW
    std::string getRegion() const;   // NEW

    // Setters
    void setMovieId(int id);
    void setTitle(const std::string& title);
    void setGenre(const std::string& genre);
    void setRating(double rating);
    void setReleaseYear(int year); // NEW
    void setLanguage(const std::string& lang); // NEW
    void setRegion(const std::string& reg);   // NEW

    // Display method
    void displayInfo() const; // UPDATED: This will be much prettier
};

#endif // MOVIE_H