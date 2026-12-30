# camera

Where a shot's camera is at each moment. A `Track` is plain data: the places it goes through, what it looks at, its lens
and roll, how it's eased, over its seconds. `Flown` is one made ready, and answers a `Pose` for a time. `Trail` is a
subject's place as a camera follows it: a little behind, never jerked.

Pure, and no state but a trail's. The door is `camera.h`. No threads: a `Flown` is immutable once made.

Places are in nodes (metres). A track that follows something has its places from that subject, whose place is handed in
each time it's asked.
