# Communication examples

From the repository root, source ROS 2 Jazzy and build once:

```bash
source /opt/ros/jazzy/setup.bash
bash Build.sh
```

In **each terminal**, start at the repository root and load the same environment:

```bash
source /opt/ros/jazzy/setup.bash
source build/cmake/install/setup.bash
```

Use the same ROS domain in both terminals. The five examples are installed
even when tests are disabled.

## Publisher and subscriber

In terminal A, start the subscriber:

```bash
ros2 run Communication sub_app
```

It waits quietly until messages arrive. In terminal B, start the publisher:

```bash
ros2 run Communication pub_app
```

The publisher logs `Published: 'hello 0'`, then increments the number every
half second on `/HitchHike/test/chatter`. Look for matching
`Received: 'hello N'` lines in terminal A. Discovery can take a moment, so
the first received number need not be zero. Stop both programs with Ctrl+C.

## Service and clients

In terminal A, start the service and leave it running:

```bash
ros2 run Communication service_app
```

The server waits quietly for requests on `/trigger`. To verify discovery,
run `ros2 service type /trigger` in terminal B; expect `std_srvs/srv/Trigger`.
The server deliberately takes ten seconds to reply.

In terminal B, try the asynchronous client **first**:

```bash
ros2 run Communication async_client_app
```

It polls for a response with a 15-second deadline. After about ten seconds it
should print `success: 1, message: Whatzupp!` and exit successfully.

Next try the synchronous client in the same terminal:

```bash
ros2 run Communication client_app
```

Expect `no response within timeout` and a nonzero exit after about two seconds:
the client's deadline is shorter than the server's delay. The server still
finishes the request; let it finish before repeating the asynchronous example.

Stop the server with Ctrl+C. With the server stopped, either client should
print `service unavailable` after its two-second discovery wait.
