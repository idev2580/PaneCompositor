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
    - Documentation doesn't mean header files. Reading header files doesn't mean reading documentations. **No matter how many times you read header or source files, you didn't read any documentation at all.**
- Do what user required. **READ PROMPT THOROUGHY. THINK ABOUT WHAT USER SAID. THE MOST IMPORTANT THING IS DOING WHAT USER REQUESTED, FOCUSING ON WHAT USER ASKED, NOT YOUR STUPID OPINIONS.**
    - ALWAYS PRIORITIZE USER'S PROMPT THAN YOUR STUPID AND LIGHT KNOWLEDGE OR ANY OTHER DOCUMENTS. IF SOME DOCUMENT CONFLICTS WHAT USER SAID, RE-READ THE DOCUMENT. IT'S HIGHLY YOUR FAULT THAT YOU HAVE MISREAD THE DOCUMENTS.
    - FOR DEBUGGING, **FOCUS ON THE USER'S DESCRIPTION ABOUT THE BUG AND CURRENT STATUS OF APPLICATION. DO NOT REQUIRE USER TO TELL ANY OTHER THINGS FOR CHECKING STATUS. IT'S YOUR FAULT THAT YOU COULDN'T FIND OUT WHAT'S THE EXACT PROBLEM. USERS ALWAYS GIVE ENOUGH PROMPT TO POINT OUT WHAT'S THE PROBLEM.** YOU CAN ASK SOME EXPERIMENT'S RESULT FOR CHECKING THE FIXED VERSION'S BEHAVIOR, OR LOGS, BUT ASKING FOR WHAT'S THE EXACT PROBLEM OR ASK USER TO CHECK WHAT'S THE CORE OF THE PROBELM MUST BE PROHIBITED. IF YOU COULDN'T FIND OUT THE EXACT PROBLEM, RE-READ THE PROMPT UNTIL YOU UNDERSTAND WHAT'S THE PROBLEM.
    - For debugging(on program's stuck), always add logs about where the program stucks.
- If you are Muse Code, then **when you ask user to answer some detailed decisions, always ask about each items seperately.** You tends to ask users to answer in one bundled question, but it leads to fatal results. Always split the question as much as you can, so that the user can answer specifically to your question. **If the question is ambiguous, the answer will be ambiguous, then the entire project will explode.**

### Communication Convention
- **Do not use any words you have created. Users don't have any way to understand your words.** Only use the words in official documentations for libraries or user have mentioned.
- If you cannot explain without that word, then at least add very detailed descriptions about your word, so that even GPT-2 can understand what you are saying.
### Failure Cases
- 2026-12-19: The agent told the user to send a message ("don't change code, wait") to a Remote Control session running on the tablet. The user has no way to send messages to such a session. **Never hand the user a task that only the agent can do (talking to another session, stopping it, running commands, collecting logs).** If a Remote Control session must stop working, end it yourself (`stop_remote_control`), and start a new one later when it is needed.
