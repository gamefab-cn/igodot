/* Post-JS injected after Emscripten runtime in Douyin Mini Game */
if (typeof GameGlobal !== 'undefined') {
	GameGlobal.Godot = Godot;
}
