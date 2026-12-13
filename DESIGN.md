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

// "normal" function, can spawn but cannot suspend.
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

// await marks a suspending call. race and join suspend on their own.
enum PatrolResult {
    Finished,
    Spotted(Entity),
    Timeout,
}

thread race_example(e: Entity, route: [Vec3]) {
    // first to finish wins. its return value becomes the variant payload.
    result := race {
        patrol(e, route)    => PatrolResult.Finished
        watch_for_player(e) => PatrolResult.Spotted
        sleep(30.0)         => PatrolResult.Timeout
    }

    match result {
        PatrolResult.Finished        => rest(e)
        PatrolResult.Spotted(target) => await chase(e, target)
        PatrolResult.Timeout         => await return_home(e)
    }
}

thread join_example(e: Entity, target: Entity) {
    // waits for all calls and returns their results in source order.
    path, weapon := join {
        find_path(e, target)
        select_weapon(e, target)
    }

    equip(e, weapon)
    await follow_path(e, path)
}

proc spawn_example(e: Entity, target: Entity) Thread {
    return spawn join_example(e, target)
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
