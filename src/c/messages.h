#pragma once

// Messages from the phone, and the hello that asks for them.

void messages_init(void);
// Asks the phone for everything, again and again until it answers. Call it when the phone comes back into reach.
void say_hello(void);
