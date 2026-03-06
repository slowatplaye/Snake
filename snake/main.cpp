#include <iostream>
#include <deque>
#include <fstream>
#include <string>
#include <random>
#include <unordered_map>
#include <SFML/Graphics.hpp>

//snake config (map config in main)
bool isGameRunning = true;
bool isSnakeAlive = true;
int startSize = 3;

//logic
enum Direction {
    UP = 1,
	DOWN = -1,
	LEFT = -2,
	RIGHT = 2
};

Direction oppositeDirection(Direction dir) {
    return static_cast<Direction>(-static_cast<int>(dir));
}

struct Vector2iHash {
    std::size_t operator()(const sf::Vector2i& v) const {
        return std::hash<unsigned>()(v.x) ^ (std::hash<unsigned>()(v.y) << 1);
    }
};

int getHighScore() {
	std::ifstream file("highscore.txt");

	if (file.is_open()) {
        int highScore;
        file >> highScore;
        file.close();
        return highScore;
    }
    return 0;
}

void attemptHighScoreWrite(int val) {
    int currentHighScore = getHighScore();
    if (val > currentHighScore) {
        std::ofstream file("highscore.txt");
        if (file.is_open()) {
            file << val;
            file.close();
        }
	}
}

class Snake;

class TileMap {

private:
    int maxApples;
    int currentApples = 0;
	int GridSize = 25;

public:
    TileMap(sf::Color color, int MaxApples) : tileColor(color), maxApples(MaxApples) {};

    sf::Vector2f tileSize;
    sf::Color tileColor;

    std::unordered_map<sf::Vector2i, sf::VertexArray, Vector2iHash> tilesStorage;
	std::unordered_map<sf::Vector2i, sf::VertexArray*, Vector2iHash> appleStorage;

    void spawnApples(Snake* snake);
    void eatApple(const sf::Vector2i& pos) {
        appleStorage.erase(pos);
        currentApples--;
    };

    bool load(sf::Vector2f windowSize, int GridSize) {
        tilesStorage.clear();
		this->GridSize = GridSize;
        int gridSize = GridSize;

        int offset = windowSize.x * 0.01f; 

        float totalGaps = offset * (gridSize - 1);
        tileSize.x = (windowSize.x - totalGaps) / gridSize;
        tileSize.y = (windowSize.y - totalGaps) / gridSize;

        for (int wid = 0; wid < gridSize; wid++) {
            for (int hei = 0; hei < gridSize; hei++) {
                sf::VertexArray tile(sf::PrimitiveType::TriangleStrip, 4);

                sf::Vector2f topLeft(
                    wid * (tileSize.x + offset),
                    hei * (tileSize.y + offset)
                );
                
                tile[0].position = topLeft;
                tile[1].position = topLeft + sf::Vector2f(tileSize.x, 0.f);
                tile[2].position = topLeft + sf::Vector2f(0.f, tileSize.y);
                tile[3].position = topLeft + sf::Vector2f(tileSize.x, tileSize.y);
                tile[0].color = tileColor;
                tile[1].color = tileColor;
                tile[2].color = tileColor;
                tile[3].color = tileColor;

				tilesStorage.emplace(sf::Vector2i(wid, hei), tile);
            }
        }
        return true;
    };

    void draw(sf::RenderWindow& window) {
        for (auto& pair : tilesStorage) {
            

            window.draw(pair.second);
        }
    }
};

class Snake {
private:
    int length;
	int movesSinceLastDirectionChange;

    sf::Color bodyColor;

    sf::Vector2i headPosition;
    Direction direction;

    std::deque<sf::VertexArray*> bodySegments;

    TileMap* tileMap;

    sf::Vector2i directionVector(Direction dir) const {
        switch (dir) {
        case UP: return sf::Vector2i(0, -1);
        case DOWN: return sf::Vector2i(0, 1);
        case LEFT: return sf::Vector2i(-1, 0);
        case RIGHT: return sf::Vector2i(1, 0);
        default: return sf::Vector2i(0, 0);
        }
    }

public:
    Snake(sf::Vector2i startPos, TileMap* map, sf::Color bodyCol) : headPosition(startPos), direction(RIGHT), length(startSize), bodyColor(bodyCol), tileMap(map) {
        auto& tiles = map->tilesStorage;

        Direction oppositeDir = oppositeDirection(direction);

        for (int i = 0; i < length; i++) {
            sf::Vector2i segPos = headPosition + directionVector(oppositeDir) * i;
            
            if (tiles.find(segPos) == tiles.end()) {
                std::cout << "Invalid starting position for the snake!" << std::endl;
                return;
			}

            sf::VertexArray& segmentTile = tiles.at(segPos);
            bodySegments.push_back(&segmentTile);
        }
    };

    void resetColor() {
        for (auto* segment : bodySegments) {
            for (std::size_t i = 0; i < segment->getVertexCount(); i++) {
                (*segment)[i].color = tileMap->tileColor;
            }
        }
    }

    ~Snake() {
		resetColor();
    };

    int getLength() const {
        return length;
	}

    bool isOnSnake(const sf::Vector2i& pos) const {
        auto& tiles = tileMap->tilesStorage;
        if (tiles.find(pos) == tiles.end()) return false;
        auto it = std::find(bodySegments.begin(), bodySegments.end(), &tiles.at(pos));
        return it != bodySegments.end();
	}

    void renderBody() {
        for (auto* segment : bodySegments) {
            for (std::size_t i = 0; i < segment->getVertexCount(); i++) {
                (*segment)[i].color = bodyColor;
            }
        }
    };

    void moveInDir() {
        auto& tiles = tileMap->tilesStorage;
        sf::Vector2i newHeadPos = headPosition + directionVector(direction);

        if (tiles.find(newHeadPos) == tiles.end()) {
            std::cout << "Snake hit the wall!" << std::endl;
			isSnakeAlive = false;
			attemptHighScoreWrite(length);
            return;
        }

        auto hitSnake = std::find(bodySegments.begin(), bodySegments.end(), &tiles.at(newHeadPos));

        if (hitSnake != bodySegments.end()) {
            std::cout << "Snake hit itself!" << std::endl;
			isSnakeAlive = false;
            attemptHighScoreWrite(length);
            return;
		}

		if (tileMap->appleStorage.find(newHeadPos) != tileMap->appleStorage.end()) {
            length++;
			tileMap->eatApple(newHeadPos);
        }


        sf::VertexArray& newHeadTile = tiles.at(newHeadPos);
        bodySegments.push_front(&newHeadTile);
        headPosition = newHeadPos;

		sf::VertexArray* tailSegment = bodySegments.back();

		for (std::size_t i = 0; i < tailSegment->getVertexCount(); i++) {
            (*tailSegment)[i].color = tileMap->tileColor;
        }

        if (static_cast<int>(bodySegments.size()) > length) {
			bodySegments.pop_back();
        }

        movesSinceLastDirectionChange++;
    }

    void changeDir(Direction newDir) {
		if (newDir == oppositeDirection(direction) || movesSinceLastDirectionChange < 1) {
            return;
        }
        direction = newDir;
		movesSinceLastDirectionChange = 0;
    };

    //void grow();
};

void TileMap::spawnApples(Snake* snake) {
    // spawn apples in random locations on the map, ensuring they don't spawn on the snake
    for (currentApples; currentApples < maxApples; currentApples++) {
        sf::Vector2i applePos;
        do {
            std::mt19937 rng(std::random_device{}());
            std::uniform_int_distribution<int> dist(0, GridSize - 1);
            applePos = sf::Vector2i(dist(rng), dist(rng));
        } while (tilesStorage.find(applePos) == tilesStorage.end() || snake->isOnSnake(applePos) || appleStorage.find(applePos) != appleStorage.end());
        sf::VertexArray& appleTile = tilesStorage.at(applePos);
        for (std::size_t i = 0; i < appleTile.getVertexCount(); i++) {
            appleTile[i].color = sf::Color::Red;
        }
        appleStorage[applePos] = &appleTile;
    }
}

int main()
{
    sf::RenderWindow window(sf::VideoMode({ 1000, 1000 }), "SFML works!");
    sf::Color tileColor(30, 30, 30, 255);
    sf::Color snakeColor(sf::Color::Green);

    TileMap snakeMap(sf::Color::Black, 5);

    const auto windowSize = static_cast<sf::Vector2f>(window.getSize());
    snakeMap.load(windowSize, 25);

    Snake snake(sf::Vector2i(10, 5), &snakeMap, snakeColor);

    // death screen stuff
    sf::RectangleShape deathScreen(windowSize);
    sf::Font deathFont("Fonts/font.ttf");
    sf::Text deathText(deathFont);
    sf::Text ScoreText(deathFont);
    sf::Text HighScoreText(deathFont);

    deathScreen.setFillColor(sf::Color(0, 0, 0, 150));

    deathText.setString("You Died!\n Press 1 to continue or anything else to exit.");
    deathText.setCharacterSize(25);
    deathText.setFillColor(sf::Color::Red);
    deathText.setPosition(
        { windowSize.x / 2.f - deathText.getLocalBounds().size.x / 2.f,
        windowSize.y / 3.f - deathText.getLocalBounds().size.y }
    );  

    ScoreText.setString("Score: ");
    ScoreText.setCharacterSize(15);
    ScoreText.setFillColor(sf::Color::White);
    ScoreText.setPosition(
        { windowSize.x / 2.f - ScoreText.getLocalBounds().size.x / 2.f,
        windowSize.y / 2.f - ScoreText.getLocalBounds().size.y }
    );


	HighScoreText.setCharacterSize(15);
	HighScoreText.setFillColor(sf::Color::White);
    HighScoreText.setPosition(
        {
            windowSize.x / 2.f - ScoreText.getLocalBounds().size.x / 2.f,
			ScoreText.getPosition().y + ScoreText.getLocalBounds().size.y + 10.f
        }
    );


    const auto onClose = [&window](const sf::Event::Closed&) {
		isGameRunning = false;
        window.close();
    };

    const auto onKeyPressed = [&window, &snake, &snakeMap, snakeColor](const sf::Event::KeyPressed& keyPressed) {
        if (keyPressed.code == sf::Keyboard::Key::W) {
            snake.changeDir(UP);
        }
        else if (keyPressed.code == sf::Keyboard::Key::S) {
            snake.changeDir(DOWN);
        }
        else if (keyPressed.code == sf::Keyboard::Key::A) {
            snake.changeDir(LEFT);
        }
        else if (keyPressed.code == sf::Keyboard::Key::D) {
			snake.changeDir(RIGHT);
		}
        else if (keyPressed.code == sf::Keyboard::Key::Num1 && !isSnakeAlive) {
			isSnakeAlive = true;
			snake.resetColor();
			snake = Snake(sf::Vector2i(10, 5), &snakeMap, snakeColor);
        }
        else if (!isSnakeAlive) {
            isGameRunning = false;
            window.close();
        }
    };


    sf::Clock clock;
	float interval = 0.1f; // Move the snake every 0.5 seconds

    while (isGameRunning && window.isOpen())
    {
		// Handle events and clear screen
        window.handleEvents(onClose, onKeyPressed);
        window.clear(sf::Color(30, 30, 30, 255));

        if (clock.getElapsedTime().asSeconds() >= interval) {
            if (isSnakeAlive) snake.moveInDir();
			snakeMap.spawnApples(&snake);
            clock.restart();
        }

		// draw everything
        snakeMap.draw(window);
        if (isSnakeAlive) { snake.renderBody(); }
        else {
            ScoreText.setString("Score: " + std::to_string(snake.getLength()));
            HighScoreText.setString("High Score: " + std::to_string(getHighScore()));

			window.draw(deathScreen);
			window.draw(deathText);
			window.draw(ScoreText);
			window.draw(HighScoreText);
        }

        window.display();
    }
}