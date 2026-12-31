#include "register_types.hpp"

#include "movie_writer_avbridge.hpp"
#include "video_stream_avbridge.hpp"
#include "video_stream_playback_avbridge.hpp"

#include <gdextension_interface.h>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

using namespace godot;

// MovieWriter keeps a raw pointer to it for the engine's lifetime.
static MovieWriterAVBridge *movie_writer = nullptr;

void initialize_avbridge_module(ModuleInitializationLevel p_level) {
    if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
        return;
    }

    ClassDB::register_class<VideoStreamAVBridge>();
    ClassDB::register_class<VideoStreamPlaybackAVBridge>();
    ClassDB::register_class<MovieWriterAVBridge>();

    MovieWriterAVBridge::register_project_settings();
    movie_writer = memnew(MovieWriterAVBridge);
    MovieWriter::add_writer(movie_writer);
}

void uninitialize_avbridge_module(ModuleInitializationLevel p_level) {
    if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
        return;
    }

    // The engine has ended the recording before unloading extensions.
    if (movie_writer) {
        memdelete(movie_writer);
        movie_writer = nullptr;
    }
}

extern "C" {

GDExtensionBool GDE_EXPORT godot_avbridge_init(
        GDExtensionInterfaceGetProcAddress p_get_proc_address,
        GDExtensionClassLibraryPtr p_library,
        GDExtensionInitialization *r_initialization) {
    godot::GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);
    init_obj.register_initializer(initialize_avbridge_module);
    init_obj.register_terminator(uninitialize_avbridge_module);
    init_obj.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
    return init_obj.init();
}

} // extern "C"
