/* Post-JS injected after Emscripten runtime in WeChat Mini Game */
if (typeof GameGlobal !== 'undefined') {
	GameGlobal.Godot = Godot;
}
