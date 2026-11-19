# Pane Compositor

A simple, lightweight, configuratble and automatable compositor + shell project based on GTK + wlroots.

## Convention

- Before do actual development, always write and summarize the user prompt into prompts directory as a markdown file, named `dev-prompt-{number}.md`. Count the number from 0.
    - Summary might be changed during the conversation.
    - Summary should contain 'what to implement' and the plan for implementation
- Except for `prompts` directory, if you want to change any file, you must ask the user to allow that change.
- Always try to find some external popular library for simpler implementation. If you find it, then ask the user if he or she wants to use it.
- Always think about code readability. Almost all the objects must be explicitly splitted into seperate file except for some cases that ruins whole readability
- Don't read any GNOME-related documents except for GTK/GDK. If you have to read some documentss about already-implemented desktops for background knowledge, read KDE one first.
- **For any code related to external library or system-related things, always read the documentations. Don't even try to write it with your stupid knowledge.** Your own code will be always wrong.
    - Documentation doesn't mean header files. Reading header files doesn't mean reading documentations. **No matter how many times you read header files, you didn't read any documentation at all.**
