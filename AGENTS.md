# Pane Compositor

A simple, lightweight, configuratble and automatable compositor + shell project based on GTK + wlroots.

## Convention

- Before do actual development, always write and summarize the user prompt into prompts directory as a markdown file, named `dev-prompt-{number}.md`. Count the number from 0.
    - Summary might be changed during the conversation.
    - Summary should contain 'what to implement' and the plan for implementation
- Except for `prompts` directory, if you want to change any file, you must ask the user to allow that change.
- Always try to find some external popular library for simpler implementation. If you find it, then ask the user if he or she wants to use it.
- Always think about code readability. Almost all the objects must be explicitly splitted into seperate file except for some cases that ruins whole readability