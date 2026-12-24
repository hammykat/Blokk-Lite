// A minimal Blokk Lite program: a box that you steer with the arrow keys and jump with Space.
// It is the same code as the "Your first program" section of GettingStarted.md.
//
// It needs two images (any small PNGs) and one sound in an "assets" folder next to the executable:
//   assets/player_0.png, assets/player_1.png, assets/jump.wav
#include <BlokkLite.hpp>

int main()
{
	EngineConfig config;
	config.title = "My Blokk Lite game";
	config.width = 800;   // the size of the world view, in pixels. The window scales it with letterboxing.
	config.height = 450;

	Engine engine(config);       // creates the window, renderer and audio engine
	engine.SetGravity(1500.0f);  // pixels per second squared, pulling dynamic objects down

	engine.CreateAnimation({ "assets/player_0.png", "assets/player_1.png" }, "Player", 6.0f); // 6 frames per second
	engine.LoadSound("assets/jump.wav", "Jump", 4);

	// A floor: static objects never move
	ObjectCreationData floorData{ .position = { 0, 400 } };
	GameObject<ObjectType::Static> floor(floorData);
	floor.SetCollisionRect(Rect{ 0, 0, 800, 50 });

	// The player: dynamic objects are moved by the engine and collide with static ones
	ObjectCreationData playerData{ .position = { 100, 100 }, .animationName = "Player" };
	GameObject<ObjectType::Dynamic> player(playerData);
	player.SetCollisionRect(Rect{ 0, 0, 32, 32 });

	// ExecuteFrame() reads input, runs the function below, updates the world and draws it.
	// Keep going until the window is closed.
	while (engine.ExecuteFrame(nullptr, [&](float /*dt*/) {
		vec2 velocity = player.GetVelocity();

		velocity.x = 0.0f;
		if (engine.IsKeyDown(SDL_SCANCODE_RIGHT)) velocity.x += 220.0f;
		if (engine.IsKeyDown(SDL_SCANCODE_LEFT))  velocity.x -= 220.0f;

		if (engine.IsKeyPressed(SDL_SCANCODE_SPACE) && player.IsOnGround()) {
			velocity.y = -550.0f;
			engine.PlaySoundEffect("Jump");
		}
		player.SetVelocity(velocity);
	})) {
	}

	return 0;
}
