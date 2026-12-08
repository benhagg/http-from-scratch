This is for me to learn how the internals of sockets and protocols (HTTP, DNS) work  
about 50% of this code is hand written so expect some abnormal technique.

## Future work
- long lived connections. right now we always close() the socket after 1 round of request and response, we should use the Connection header to determine whether we close or not. We will also keep 1 connection open over 1 child process. so we dont create a new process for each client request.
- Server "serves" stuff based on the route we call. i think for this example we could use /file or /video which the server will use to serve different media types, as well as /endpoint1 or endpoint/2 which the server uses to return dummy data in json or text format. We should also handle redirects. so the server will redirect to another server.
- other protocols, websockets, ftp, http streaming.
- non text based protocols, audio or video would be cool to learn.
