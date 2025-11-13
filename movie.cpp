#include "Movie.h"
#include <iomanip> // NEW: For std::setprecision

// UPDATED: Default constructor
Movie::Movie() : movieId(0), title(""), genre(""), releaseYear(0), language(""), region(""), rating(0.0) {}

// UPDATED: Parameterized constructor
Movie::Movie(int id, const std::string& title, const std::string& genre, 
             int year, const std::string& lang, const std::string& reg, double rating)
    : movieId(id), 
      title(title), 
      genre(genre), 
      releaseYear(year), 
      language(lang), 
      region(reg), 
      rating(rating) {}

// --- Getters ---
int Movie::getMovieId() const { return movieId; }
std::string Movie::getTitle() const { return title; }
std::string Movie::getGenre() const { return genre; }
double Movie::getRating() const { return rating; }
int Movie::getReleaseYear() const { return releaseYear; } // NEW
std::string Movie::getLanguage() const { return language; }  // NEW
std::string Movie::getRegion() const { return region; }    // NEW

// --- Setters ---
void Movie::setMovieId(int id) { movieId = id; }
void Movie::setTitle(const std::string& t) { title = t; }
void Movie::setGenre(const std::string& g) { genre = g; }
void Movie::setRating(double r) { rating = r; }
void Movie::setReleaseYear(int year) { releaseYear = year; } // NEW
void Movie::setLanguage(const std::string& lang) { language = lang; } // NEW
void Movie::setRegion(const std::string& reg) { region = reg; }   // NEW

// UPDATED: Greatly improved display function
void Movie::displayInfo() const {
    std::cout << "----------------------------------------\n";
    std::cout << " ID: " << movieId << "\n";
    std::cout << " Title: " << title << " (" << releaseYear << ")\n";
    std::cout << "   Genre: " << genre << "\n";
    std::cout << "   Language: " << language << "\n";
    std::cout << "   Region: " << region << "\n";
    std::cout << "   Rating: " << std::fixed << std::setprecision(1) << rating << "/10.0\n";
    std::cout << "----------------------------------------" << std::endl;
}