# Projects & Scenes

SnowEditor manages projects backed by `.snow/project.yaml` and supports multiple scenes per project with unsaved-change protection.

## Creating, Opening & Saving Projects

- **New Project (++ctrl+n++)**: Opens a folder picker (defaulting to `Documents\SnowProjects`), names the project after the chosen folder, and creates `.snow/project.yaml` and `Assets/`.
- **Open Project (++ctrl+o++) & Open Recent**: Opens an existing project folder containing `.snow/project.yaml` and immediately refreshes the Scene selector, **Scene Outliner**, **Properties**, **Render Settings**, and **Asset Browser** (switching the Asset Browser to **Project** scope).
- **Recent Projects & Auto-Load**: `RecentProjectsStore` persists the last opened project and up to 12 recent projects in `%APPDATA%\SnowEditor\editor_state.json`, and also auto-discovers valid manifest-based projects in `Documents\SnowProjects`. On startup, SnowEditor opens any project path passed on the command line or falls back to the last opened project.
- **Dirty Tracking & Unsaved Guard**: Modifying scenes, entities, components, materials, or render settings marks the project dirty (`*` shown next to the project name in the title bar). **Save Project (++ctrl+s++)** flushes all modified materials and writes `.snow/project.yaml` atomically. Attempting to create, open, or close a project—or exit SnowEditor—with unsaved changes prompts a **Save / Don't Save / Cancel** dialog.
- **Close Project**: Returns to an untitled default scene, clears the auto-load path, and switches the Asset Browser back to **Engine** assets.

## Managing Scenes

A single `.snow/project.yaml` can contain multiple scenes, each storing its own entity hierarchy, render settings, and editor camera state:

- **Create Scene**: Click the `+` button next to the toolbar **Scene** dropdown or choose **Scene → New Scene**. The new scene (`Scene N`) activates immediately.
- **Switch Scene**: Select any scene from the toolbar **Scene** dropdown.
- **Delete Active Scene**: Choose **Scene → Delete Active Scene** (enabled whenever the project has more than one scene).
