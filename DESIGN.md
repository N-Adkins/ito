personal docs:

current idea is to basically make a language where there's two types of functions, ones that can be interrupted and ones that can not.
serializing an active "fiber" or true execution thread will be possible due to this, as well as maintaining game state and preventing TOCTOU bugs
by preventing yields inside of the normal functions. they will be basically "atomic" functions.

just writing this all down for later reference

general syntax ideas:

```
import thing { foo, bar, other as thing2 }

const CONST_VALUE: type = value

// comments like this

struct StructType {
    member1: Vec3? // nullable type
    member2: [Vec3] // array
    member3: f32 = 1.0 // default values
}

// tagged union like rust
enum EnumType {
    Thing,
    Thing2(Vec3),
    OtherThing(payload_1: f32, payload_2: i32)
}

// inferred type things
initialized_value: StructType = {
    member1: { x: 10.0, y: 10.0, z: 4.0 },
    member2: [
        { x: 10.0, y: 10.0, z: 4.0 }
    ],
}

// here's a lot of the concurrency-native features I plan to have

// "normal" function, can't call thread functions or yield.
// considered almost "atomic" since it is guaranteed to run
// to completion without being yielded (unless externally by host maybe?)
proc thing(arg: f32) f32 {
    return arg
}

// "thread" function - can yield and call proc functions.
// we need to add some kind of notion in the runtime of non-owning references to 
// host data, like if something holds a non-owning pointer to the map for example 
// or something like that. Because since these functions can yield it could cause
// concurrency related bugs, use-after-free, etc. maybe can call it "is_transient" on the type
thread threaded_thing() {
    thing := game.transient_thing()
    yield
    use_thing(thing) // compile error!!
}

thread ok_threaded_thing() {
    // easiest check will be just checking if there is a yield in scope.
    // however, this might be able to be loosened. probably we can do
    // some kind of static analysis where we just see when it is last used
    // and "drop" the value after that in terms of transience.
    stored_thing: idk? = null
    {
        thing := game.transient_thing()
        stored_thing = thing.clone() // or some other way to remove the "transiency" if that's a word
    }
    yield
    use_thing(stored_thing) // ok!
}

thread race_example(e: Entity, route: [Vec3]) {
    spotted: Entity? = null
    
    // launches all statements (maybe enforced as just calls? of thread functions)
    // concurrently. stops when any of them return!
    race {
        patrol(e, route) // loops
        spotted = watch_for_player(e) // returns player if spotted (just a dummy example)
    }

    // at this point, one of the two has finished. so we can check if a player was spotted
    if target := spotted { // unwrap syntax (probably will be changed, target is "Entity" type here rather than "Entity?")
        thing(target)
    }
}

thread join_example() {
    // launches all statements concurrently, pauses parent until they ALL return
    join {
        short_func()
        medium_func()
        long_func()
    }
    // took however "long_func" took at this point
}

proc spawn_example() Thread {
    // non-suspending way to launch a thread function, with a "thread" handle that has methods
    // like "is_done(), cancel(), join(), etc"
    // because it's non-suspending, proc functions can use this!
    return spawn join_example()
}

// Basically the main idea is just that proc functions have the main functionality while the thread functions
// should compose them in a clean way

// toying with the idea of multiple return (not a true tuple type, more like go or odin)
// kind of like this. They'll need to be destructed immediately.
proc test() (i32, bool) {
    thing, other_thing := test(); // this kinda idea
    return test() // probably allow returns without binding.
    
    //also maybe for functions with 2+ args you can auto populate the fields like this:
    thing_with_3_fields(test(), 2);
}

```

Ideally this should be two passes on the compiler for speed
